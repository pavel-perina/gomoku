add_executable(gomoku_cli main.cpp)

target_link_libraries(gomoku_cli PRIVATE
    gomoku_engine
    ${CURSES_LIBRARIES}
)

target_include_directories(gomoku_cli PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CURSES_INCLUDE_DIR}
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gomoku_cli PRIVATE -Wall -Wextra -Wpedantic)
endif()
