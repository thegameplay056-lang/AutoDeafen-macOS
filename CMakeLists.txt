
cmake_minimum_required(VERSION 3.21)

# Target your Intel Mac
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "x86_64")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(AutoDeafen VERSION 2.0.0)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    src/*.cpp
    src/*.h
)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

# Windows-only settings
if(WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN)
    target_link_libraries(${PROJECT_NAME} ws2_32)
endif()

if(NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "GEODE_SDK is not set!")
endif()

add_subdirectory(
    $ENV{GEODE_SDK}
    ${CMAKE_CURRENT_BINARY_DIR}/geode
)

setup_geode_mod(${PROJECT_NAME})
