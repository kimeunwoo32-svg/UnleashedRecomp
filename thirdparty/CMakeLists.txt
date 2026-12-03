cmake_policy(SET CMP0077 NEW)

set(MSDF_ATLAS_BUILD_STANDALONE OFF)
set(MSDF_ATLAS_USE_SKIA OFF)
set(MSDF_ATLAS_NO_ARTERY_FONT ON)
set(MSDFGEN_DISABLE_PNG ON)

set(SDL2MIXER_DEPS_SHARED OFF)
set(SDL2MIXER_VENDORED ON)
set(SDL2MIXER_FLAC OFF)
set(SDL2MIXER_MOD OFF)
set(SDL2MIXER_MP3 OFF)
set(SDL2MIXER_MIDI OFF)
set(SDL2MIXER_OPUS OFF)
set(SDL2MIXER_VORBIS "VORBISFILE")
set(SDL2MIXER_WAVPACK OFF)

if (CMAKE_SYSTEM_NAME MATCHES "Linux")
    set(SDL_VULKAN_ENABLED ON CACHE BOOL "")
endif()

if (WIN32)
    set(D3D12_AGILITY_SDK_ENABLED ON CACHE BOOL "")
endif()

if (WIN32 AND UNLEASHED_RECOMP_ARCHITECTURE STREQUAL "arm64")
    # Workaround for https://github.com/libsdl-org/SDL/issues/16481
    # This also works around an issue caused by SDL2 adjusting the stack
    # probe threshold way too high, causing an immediate crash with LTO
    # on a function moving the stack pointer past the guard page. This
    # issue does not exist with SDL3 as SDL_LIBC is the default.
    set(SDL_LIBC ON CACHE BOOL "" FORCE)
endif()

add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/msdf-atlas-gen")
add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/nativefiledialog-extended")
add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/o1heap")
add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/SDL")
add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/SDL_mixer")
if (EMSCRIPTEN)
    # Stage the browser renderer into the pinned plume submodule before it is
    # added as a CMake target. The native submodule remains untouched.
    set(PLUME_WEBGPU_ROOT "${CMAKE_SOURCE_DIR}/web/plume-webgpu")
    set(PLUME_WEBGPU_SOURCE "${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/plume")
    if (NOT EXISTS "${PLUME_WEBGPU_SOURCE}/CMakeLists.txt")
        message(FATAL_ERROR "The plume submodule is missing. Initialize repository submodules before configuring the browser build.")
    endif()

    set(PLUME_WEBGPU_FILES
        plume_webgpu.cpp plume_webgpu.h
        plume_browser_host.cpp
        plume_webgpu_device.cpp plume_webgpu_device.h
        plume_command_queue.cpp plume_command_queue.h
        plume_swapchain.cpp plume_swapchain.h
        plume_buffer.cpp plume_buffer.h
        plume_format_mapping.cpp plume_format_mapping.h
        plume_shader.cpp plume_shader.h
        plume_pipeline.cpp plume_pipeline.h
        plume_texture.cpp plume_texture.h
        plume_bindings.cpp plume_bindings.h
    )
    foreach (PLUME_WEBGPU_FILE IN LISTS PLUME_WEBGPU_FILES)
        configure_file(
            "${PLUME_WEBGPU_ROOT}/${PLUME_WEBGPU_FILE}"
            "${PLUME_WEBGPU_SOURCE}/${PLUME_WEBGPU_FILE}"
            COPYONLY
        )
    endforeach()

    file(READ "${PLUME_WEBGPU_SOURCE}/CMakeLists.txt" PLUME_WEBGPU_CMAKE)
    if (NOT PLUME_WEBGPU_CMAKE MATCHES "plume_browser_host.cpp")
        find_package(Git REQUIRED)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${PLUME_WEBGPU_SOURCE}" apply --check
                "${PLUME_WEBGPU_ROOT}/patches/0001-emscripten-render-window.patch"
            RESULT_VARIABLE PLUME_PATCH1_CHECK
        )
        if (NOT PLUME_PATCH1_CHECK EQUAL 0)
            message(FATAL_ERROR "The pinned plume source does not match the expected browser patch base.")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${PLUME_WEBGPU_SOURCE}" apply
                "${PLUME_WEBGPU_ROOT}/patches/0001-emscripten-render-window.patch"
            RESULT_VARIABLE PLUME_PATCH1_RESULT
        )
        if (NOT PLUME_PATCH1_RESULT EQUAL 0)
            message(FATAL_ERROR "Failed to apply the browser RenderWindow patch.")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${PLUME_WEBGPU_SOURCE}" apply --check
                "${PLUME_WEBGPU_ROOT}/patches/0002-emscripten-cmake-backend.patch"
            RESULT_VARIABLE PLUME_PATCH2_CHECK
        )
        if (NOT PLUME_PATCH2_CHECK EQUAL 0)
            message(FATAL_ERROR "The browser WebGPU backend patch could not be applied.")
        endif()
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${PLUME_WEBGPU_SOURCE}" apply
                "${PLUME_WEBGPU_ROOT}/patches/0002-emscripten-cmake-backend.patch"
            RESULT_VARIABLE PLUME_PATCH2_RESULT
        )
        if (NOT PLUME_PATCH2_RESULT EQUAL 0)
            message(FATAL_ERROR "Failed to apply the browser WebGPU backend patch.")
        endif()
    endif()

    find_program(PLUME_CARGO_EXECUTABLE cargo REQUIRED)
    set(PLUME_WEBGPU_RUST_DIR "${PLUME_WEBGPU_ROOT}/spirv-to-wgsl")
    set(PLUME_WEBGPU_RUST_LIBRARY
        "${PLUME_WEBGPU_RUST_DIR}/target/wasm32-unknown-emscripten/release/libunleashed_spirv_to_wgsl.a")
    file(GLOB_RECURSE PLUME_WEBGPU_RUST_SOURCES
        "${PLUME_WEBGPU_RUST_DIR}/src/*.rs"
        "${PLUME_WEBGPU_RUST_DIR}/Cargo.toml"
        "${PLUME_WEBGPU_RUST_DIR}/Cargo.lock"
    )
    add_custom_command(
        OUTPUT "${PLUME_WEBGPU_RUST_LIBRARY}"
        COMMAND "${PLUME_CARGO_EXECUTABLE}" build
            --manifest-path "${PLUME_WEBGPU_RUST_DIR}/Cargo.toml"
            --release --target wasm32-unknown-emscripten
        DEPENDS ${PLUME_WEBGPU_RUST_SOURCES}
        WORKING_DIRECTORY "${PLUME_WEBGPU_RUST_DIR}"
        COMMENT "Building the SPIR-V to WGSL converter for WebAssembly"
        VERBATIM
    )
    add_custom_target(unleashed_spirv_to_wgsl DEPENDS "${PLUME_WEBGPU_RUST_LIBRARY}")
endif()

add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/plume")

if (EMSCRIPTEN)
    target_link_libraries(plume PUBLIC "${PLUME_WEBGPU_RUST_LIBRARY}")
    target_link_options(plume PUBLIC "-sUSE_WEBGPU=1" "-sASYNCIFY=1")
    add_dependencies(plume unleashed_spirv_to_wgsl)
endif()

if (APPLE)
    add_subdirectory("${UNLEASHED_RECOMP_THIRDPARTY_ROOT}/MoltenVK")
endif()
