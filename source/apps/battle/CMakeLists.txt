add_executable(gomoku_battle main.cpp)

target_link_libraries(gomoku_battle PRIVATE gomoku_engine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gomoku_battle PRIVATE -Wall -Wextra -Wpedantic)
endif()
