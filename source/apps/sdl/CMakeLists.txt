set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)

set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp
)

if(NOT EMSCRIPTEN)
    # ── Native build ──────────────────────────────────────────
    add_executable(gomoku_sdl main.cpp ${IMGUI_SOURCES})

    target_link_libraries(gomoku_sdl PRIVATE
        gomoku_engine
        SDL3::SDL3
    )

    target_include_directories(gomoku_sdl PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
    )

else()
    # ── Emscripten build ──────────────────────────────────────
    add_executable(gomoku_sdl main.cpp ${IMGUI_SOURCES})

    target_link_libraries(gomoku_sdl PRIVATE
        gomoku_engine
    )

    target_include_directories(gomoku_sdl PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
    )

    set(EMSCRIPTEN_FLAGS
        -sUSE_SDL=3
        -sWASM=1
        -sALLOW_MEMORY_GROWTH=1
    )

    target_compile_options(gomoku_sdl PRIVATE ${EMSCRIPTEN_FLAGS})
    target_link_options(gomoku_sdl PRIVATE ${EMSCRIPTEN_FLAGS})

    set_target_properties(gomoku_sdl PROPERTIES SUFFIX ".html")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(gomoku_sdl PRIVATE -Wall -Wextra -Wpedantic)
endif()
