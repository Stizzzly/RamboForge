cmake_minimum_required(VERSION 3.20)

project(RamboForge VERSION 0.1.0 LANGUAGES CXX)
include(CTest)
option(RAMBOFORGE_BUILD_APP "Build the SDL3/ImGui desktop frontend" ON)
option(RAMBOFORGE_BUILD_HEADLESS "Build the command-line regression runner" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MINGW)
    get_filename_component(RAMBOFORGE_MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    get_filename_component(RAMBOFORGE_MINGW_ROOT "${RAMBOFORGE_MINGW_BIN_DIR}" DIRECTORY)
    list(PREPEND CMAKE_PREFIX_PATH "${RAMBOFORGE_MINGW_ROOT}")
endif()

add_subdirectory(third_party/forge6502 EXCLUDE_FROM_ALL)

add_library(RamboForgeCore
    core/audio/audio_mixer.cpp
    core/bus/bus.cpp
    core/cartridge/cartridge.cpp
    core/console/console.cpp
    core/controller/controller.cpp
    core/riot/riot.cpp
    core/tia/tia.cpp
    core/video/ntsc_palette.cpp
)
target_include_directories(RamboForgeCore PUBLIC core)
target_link_libraries(RamboForgeCore PUBLIC Forge6502::Core)
target_compile_options(RamboForgeCore PRIVATE -Wall -Wextra -Wpedantic)

if(BUILD_TESTING)
    add_executable(RamboForgeTests tests/test_main.cpp tests/core_tests.cpp)
    target_link_libraries(RamboForgeTests PRIVATE RamboForgeCore)
    target_include_directories(RamboForgeTests PRIVATE tests/third_party)
    target_compile_options(RamboForgeTests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME RamboForgeTests COMMAND RamboForgeTests)
endif()

function(ramboforge_copy_mingw_runtime target)
    if(MINGW)
        foreach(runtimeDll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${RAMBOFORGE_MINGW_BIN_DIR}/${runtimeDll}" "$<TARGET_FILE_DIR:${target}>")
        endforeach()
    endif()
endfunction()

if(RAMBOFORGE_BUILD_HEADLESS)
    add_executable(RamboForgeHeadless tools/headless_runner.cpp)
    target_link_libraries(RamboForgeHeadless PRIVATE RamboForgeCore)
    target_compile_options(RamboForgeHeadless PRIVATE -Wall -Wextra -Wpedantic)
    ramboforge_copy_mingw_runtime(RamboForgeHeadless)
endif()

if(TARGET RamboForgeTests)
    ramboforge_copy_mingw_runtime(RamboForgeTests)
endif()

if(RAMBOFORGE_BUILD_APP)
find_package(SDL3 CONFIG REQUIRED)

add_executable(RamboForgeApp
    src/main.cpp
    app/audio_sink.cpp
    app/debugger_ui.cpp
    app/game_library.cpp
    app/input_bindings.cpp
    app/rom_metadata.cpp
    app/video_presenter.cpp
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl3.cpp
    third_party/imgui/backends/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(RamboForgeApp PRIVATE app third_party/imgui third_party/imgui/backends)
target_compile_definitions(RamboForgeApp PRIVATE RAMBOFORGE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(RamboForgeApp PRIVATE RamboForgeCore SDL3::SDL3)
target_compile_options(RamboForgeApp PRIVATE -Wall -Wextra -Wpedantic)
ramboforge_copy_mingw_runtime(RamboForgeApp)

add_custom_command(TARGET RamboForgeApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:RamboForgeApp>"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:RamboForgeApp>/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Jura[wght].ttf" "$<TARGET_FILE_DIR:RamboForgeApp>/assets/fonts/Jura[wght].ttf"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Jura-OFL.txt" "$<TARGET_FILE_DIR:RamboForgeApp>/assets/fonts/Jura-OFL.txt")
endif()
