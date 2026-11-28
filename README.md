# AutoDeafen — macOS Port

A macOS-focused port of **AutoDeafen**, a Geometry Dash Geode mod that automatically deafens Discord at a configurable level percentage and undeafens when the attempt ends.

This repository contains the macOS port maintained by **thegameplay056-lang**. The original AutoDeafen project was created by [Lynxdeer](https://github.com/Lynxdeer/AutoDeafen); this port builds on that project.

## Features

- Automatically deafen Discord when a level reaches the configured percentage.
- Undeafen when the player wins or dies.
- Configure the percentage separately for each level.
- Configure the default percentage and whether the feature is enabled by default.
- Discord integration through Discord IPC and OAuth.

## Platform

The current CMake configuration explicitly targets **Intel macOS (`x86_64`)**. Apple Silicon support is not configured in this version.

## Requirements

- Geometry Dash for macOS
- [Geode SDK](https://github.com/geode-sdk/geode)
- CMake 3.21 or newer
- A C++23-capable compiler/toolchain
- Discord desktop app

The project expects the `GEODE_SDK` environment variable to point to your Geode SDK checkout.

## Build on macOS

From the project directory, set `GEODE_SDK` to the location of your Geode SDK, then configure and build:

```sh
export GEODE_SDK="/path/to/geode-sdk"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

cmake --build build --config Release -j"$(sysctl -n hw.ncpu)"
```

Replace `/path/to/geode-sdk` with the actual SDK directory on your Mac. The build uses the architecture declared in `CMakeLists.txt` (`x86_64`).

## Discord setup

AutoDeafen uses Discord OAuth credentials and Discord IPC. Open the mod's setup popup in Geometry Dash and follow its setup instructions.

Keep your Discord **client secret** private; never commit it, post it in an issue, or include it in screenshots.

## Repository contents

- `src/` — mod source code
- `mod.json` — Geode mod metadata and settings
- `CMakeLists.txt` — CMake/Geode build configuration
- `.github/workflows/` — GitHub Actions workflow

Generated build directories and local build logs are intentionally excluded from the repository.

## Credits

- Original AutoDeafen: [Lynxdeer/AutoDeafen](https://github.com/Lynxdeer/AutoDeafen)
- macOS port: [thegameplay056-lang/AutoDeafen-macOS](https://github.com/thegameplay056-lang/AutoDeafen-macOS)

This is a community port and is not an official Geometry Dash or Discord project.
