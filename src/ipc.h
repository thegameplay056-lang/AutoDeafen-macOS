#pragma once

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>

namespace ipc {

    inline std::atomic<bool> authenticated = false;
    inline int discordPipe = -1;
    inline std::thread drainThread;
    inline std::mutex pipeMutex;

    inline bool sendAll(int fd, const void* data, size_t length) {
        const char* ptr = static_cast<const char*>(data);

        while (length > 0) {
            ssize_t sent = send(fd, ptr, length, 0);

            if (sent < 0 && errno == EINTR) {
                continue;
            }

            if (sent <= 0) {
                return false;
            }

            ptr += sent;
            length -= static_cast<size_t>(sent);
        }

        return true;
    }

    inline bool readAll(int fd, void* data, size_t length) {
        char* ptr = static_cast<char*>(data);

        while (length > 0) {
            ssize_t received = recv(fd, ptr, length, 0);

            if (received < 0 && errno == EINTR) {
                continue;
            }

            if (received <= 0) {
                return false;
            }

            ptr += received;
            length -= static_cast<size_t>(received);
        }

        return true;
    }

    // Discord on macOS normally places its IPC socket inside TMPDIR,
    // for example /var/folders/.../T/discord-ipc-0.
    // Keep /tmp as a fallback for other Discord/runtime configurations.
    inline int connectToDiscord() {
        std::vector<std::string> directories;

        if (const char* tempDir = std::getenv("TMPDIR")) {
            std::string directory(tempDir);

            while (directory.size() > 1 && directory.back() == '/') {
                directory.pop_back();
            }

            if (!directory.empty()) {
                directories.push_back(directory);
            }
        }

        directories.emplace_back("/tmp");

        for (const auto& directory : directories) {
            for (int i = 0; i < 10; i++) {
                std::string path =
                    directory + "/discord-ipc-" + std::to_string(i);

                sockaddr_un address{};

                if (path.size() >= sizeof(address.sun_path)) {
                    continue;
                }

                int fd = socket(AF_UNIX, SOCK_STREAM, 0);

                if (fd < 0) {
                    continue;
                }

                int noSignal = 1;
                setsockopt(
                    fd,
                    SOL_SOCKET,
                    SO_NOSIGPIPE,
                    &noSignal,
                    sizeof(noSignal)
                );

                address.sun_family = AF_UNIX;
                std::strncpy(
                    address.sun_path,
                    path.c_str(),
                    sizeof(address.sun_path) - 1
                );

                if (connect(
                    fd,
                    reinterpret_cast<sockaddr*>(&address),
                    sizeof(address)
                ) == 0) {
                    log::info(
                        "AutoDeafen: connected to Discord IPC at {}",
                        path
                    );
                    return fd;
                }

                close(fd);
            }
        }

        log::warn(
            "AutoDeafen: could not find a Discord IPC socket in TMPDIR or /tmp"
        );
        return -1;
    }

    inline bool sendFrame(int opcode, const std::string& json) {
        std::lock_guard<std::mutex> lock(pipeMutex);

        if (discordPipe < 0) {
            return false;
        }

        int32_t header[2] = {
            static_cast<int32_t>(opcode),
            static_cast<int32_t>(json.size())
        };

        if (!sendAll(discordPipe, header, sizeof(header)) ||
            !sendAll(discordPipe, json.data(), json.size())) {
            log::warn("AutoDeafen: failed to send a Discord IPC frame");
            return false;
        }

        return true;
    }

    inline bool drainFrame(int pipe) {
        int32_t header[2] = {};

        if (!readAll(pipe, header, sizeof(header))) {
            return false;
        }

        int32_t length = header[1];

        if (length < 0 || length > 16 * 1024 * 1024) {
            log::warn("AutoDeafen: Discord IPC returned an invalid frame size");
            return false;
        }

        std::string payload(static_cast<size_t>(length), '\0');

        if (length > 0 &&
            !readAll(pipe, payload.data(), static_cast<size_t>(length))) {
            return false;
        }

        // Discord's reply tells us whether it accepted the command.
        // Do not log normal AUTHENTICATE data or user information.
        if (payload.find("\"evt\":\"ERROR\"") != std::string::npos ||
            payload.find("\"evt\": \"ERROR\"") != std::string::npos) {
            log::warn("AutoDeafen: Discord RPC error response: {}", payload);
        } else if (
            payload.find("SET_VOICE_SETTINGS") != std::string::npos &&
            payload.find("autodeafen") != std::string::npos
        ) {
            log::info("AutoDeafen: Discord replied to SET_VOICE_SETTINGS: {}", payload);
        } else if (payload.find("AUTHENTICATE") != std::string::npos) {
            log::info("AutoDeafen: Discord returned an AUTHENTICATE response");
            if (payload.find("\"rpc\"") != std::string::npos) {
                log::info("AutoDeafen: Discord token includes the rpc scope");
            } else {
                log::warn("AutoDeafen: Discord AUTHENTICATE response did not show the rpc scope");
            }
        }

        return true;
    }

    inline void drainLoop(int pipe) {
        while (pipe >= 0 && authenticated) {
            if (!drainFrame(pipe)) {
                break;
            }
        }

        log::warn("AutoDeafen: Discord IPC connection closed");

        authenticated = false;

        {
            std::lock_guard<std::mutex> lock(pipeMutex);

            if (discordPipe == pipe) {
                discordPipe = -1;
            }
        }

        close(pipe);
    }

    inline bool initializeDiscordAuth() {
        if (DISCORD_ACCESS_TOKEN.empty()) {
            log::warn("AutoDeafen: Discord access token is empty");
            return false;
        }

        int pipe = connectToDiscord();

        if (pipe < 0) {
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(pipeMutex);
            discordPipe = pipe;
        }

        const std::string handshake =
            R"({"v": 1, "client_id": ")" + CLIENT_ID + R"("})";

        if (!sendFrame(0, handshake)) {
            close(pipe);
            std::lock_guard<std::mutex> lock(pipeMutex);
            discordPipe = -1;
            return false;
        }

        if (!drainFrame(pipe)) {
            log::warn("AutoDeafen: Discord IPC handshake failed");
            close(pipe);
            std::lock_guard<std::mutex> lock(pipeMutex);
            discordPipe = -1;
            return false;
        }

        const std::string authRequest =
            R"({"cmd": "AUTHENTICATE", "args": {"access_token": ")"
            + DISCORD_ACCESS_TOKEN +
            R"("},"nonce": "auth"})";

        if (!sendFrame(1, authRequest)) {
            close(pipe);
            std::lock_guard<std::mutex> lock(pipeMutex);
            discordPipe = -1;
            return false;
        }

        if (!drainFrame(pipe)) {
            log::warn("AutoDeafen: Discord IPC authentication failed");
            close(pipe);
            std::lock_guard<std::mutex> lock(pipeMutex);
            discordPipe = -1;
            return false;
        }

        authenticated = true;

        log::info("AutoDeafen: Discord IPC authenticated successfully");

        drainThread = std::thread(drainLoop, pipe);
        drainThread.detach();

        return true;
    }

    inline void deafen(bool shouldDeafen) {
        if (!authenticated || discordPipe < 0) {
            log::warn(
                "AutoDeafen: cannot change Discord deafen state; IPC is not connected"
            );
            return;
        }

        std::thread([shouldDeafen] {
            const std::string request =
                R"({"cmd": "SET_VOICE_SETTINGS", "args": { "deaf": )"
                + std::string(shouldDeafen ? "true" : "false")
                + R"( }, "nonce": "autodeafen" })";

            if (sendFrame(1, request)) {
                log::info(
                    "AutoDeafen: sent Discord deaf={}",
                    shouldDeafen ? "true" : "false"
                );
            }
        }).detach();
    }

}
