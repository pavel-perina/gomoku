cmake_minimum_required(VERSION 3.20)
project(gomoku CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Main executable
add_executable(gomoku
    main.cpp
)

target_include_directories(gomoku PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Threading
find_package(Threads REQUIRED)
target_link_libraries(gomoku Threads::Threads)

# ncurses
find_package(Curses REQUIRED)
target_include_directories(gomoku PRIVATE ${CURSES_INCLUDE_DIR})
target_link_libraries(gomoku ${CURSES_LIBRARIES})

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gomoku PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Default weights file
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/default_weights.csv
    ${CMAKE_CURRENT_BINARY_DIR}/default_weights.csv
    COPYONLY
)
