cmake_minimum_required(VERSION 3.20)
project(gomoku CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default build type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

# ── Build options ──────────────────────────────────────────────
option(BUILD_BATTLE "Build bot vs bot tournament app" ON)
option(BUILD_CLI    "Build ncurses human vs bot app"  ON)
option(BUILD_SDL    "Build SDL3 GUI app"              OFF)

# ── Common dependencies ───────────────────────────────────────
find_package(Threads REQUIRED)

# ── Engine library (header-only, always built) ────────────────
add_subdirectory(source/engine)

# ── Apps ──────────────────────────────────────────────────────
if(BUILD_BATTLE)
    add_subdirectory(source/apps/battle)
endif()

if(BUILD_CLI)
    find_package(Curses REQUIRED)
    add_subdirectory(source/apps/cli)
endif()

if(BUILD_SDL)
    if(NOT EMSCRIPTEN)
        find_package(SDL3 REQUIRED CONFIG)
    endif()
    add_subdirectory(source/apps/sdl)
endif()

# ── Copy weight data files to build directory ─────────────────
file(GLOB WEIGHT_FILES "${CMAKE_SOURCE_DIR}/data/*.csv")
foreach(WEIGHT_FILE ${WEIGHT_FILES})
    get_filename_component(WEIGHT_NAME ${WEIGHT_FILE} NAME)
    configure_file(${WEIGHT_FILE} ${CMAKE_BINARY_DIR}/${WEIGHT_NAME} COPYONLY)
endforeach()
