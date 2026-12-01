cmake_minimum_required(VERSION 3.20)
project(UnleashedRecompWebSmoke LANGUAGES CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure this target with the Emscripten toolchain (emcmake cmake).")
endif()

add_executable(unleashed_web_smoke main.cpp webgpu_probe.cpp webgpu_canvas_renderer.cpp webgpu_canvas_surface.cpp plume_webgpu_compat.cpp)
target_compile_features(unleashed_web_smoke PRIVATE cxx_std_20)

# Enable Emscripten's WebGPU C API for the C++ resource probe.
target_compile_options(unleashed_web_smoke PRIVATE "-sUSE_WEBGPU=1")

set_target_properties(unleashed_web_smoke PROPERTIES
    OUTPUT_NAME "index"
    SUFFIX ".html"
)

target_link_options(unleashed_web_smoke PRIVATE
    "-sALLOW_MEMORY_GROWTH=1"
    "-sENVIRONMENT=web"
    "-sEXIT_RUNTIME=0"
    "-sASSERTIONS=1"
    "-sUSE_WEBGPU=1"
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
)
