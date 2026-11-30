cmake_minimum_required(VERSION 3.20)
project(UnleashedRecompWebSmoke LANGUAGES CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure this target with the Emscripten toolchain (emcmake cmake).")
endif()

add_executable(unleashed_web_smoke main.cpp)
target_compile_features(unleashed_web_smoke PRIVATE cxx_std_20)

set_target_properties(unleashed_web_smoke PROPERTIES
    OUTPUT_NAME "index"
    SUFFIX ".html"
)

target_link_options(unleashed_web_smoke PRIVATE
    "-sALLOW_MEMORY_GROWTH=1"
    "-sENVIRONMENT=web"
    "-sEXIT_RUNTIME=0"
    "-sASSERTIONS=1"
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
)
