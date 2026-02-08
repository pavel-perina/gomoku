add_library(gomoku_engine INTERFACE)

target_include_directories(gomoku_engine INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(gomoku_engine INTERFACE
    Threads::Threads
)
