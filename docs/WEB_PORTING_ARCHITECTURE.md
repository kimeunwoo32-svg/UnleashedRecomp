# Browser Port Architecture Map

This is an implementation map for the experimental `web-port-experiment` branch.
It is based on the current `UnleashedRecomp/CMakeLists.txt` and
`UnleashedRecompLib/CMakeLists.txt`. It is not evidence that the game already
builds with Emscripten.

## 1. Keep the native target intact

Do not replace the existing desktop executable or globally add Emscripten flags
to the root project. The current application target links desktop dependencies
and selects OS-specific source files at configure time. The browser experiment
should remain an isolated target until each dependency has a browser equivalent.

The current application links (among others):

- SDL2 and SDL2_mixer
- plume (the project's graphics/RHI layer)
- nfd (native file dialogs)
- CURL
- X11 on Linux and Win32 system libraries on Windows
- UnleashedRecompLib, fmt, zstd, toml++, xxHash, and other libraries

The current CMake configuration also invokes DirectX shader compiler tooling to
generate SPIR-V shader headers (and DXIL headers on the D3D12 path). These build
steps need a separate WebGPU shader strategy; browser WGSL is not a drop-in
replacement for the existing generated shader binaries.

## 2. Source groups that need a browser implementation

| Existing source group | Current files / integration point | Browser-port work |
|---|---|---|
| Application entry | `app.cpp`, `main.cpp`, `sdl_listener.cpp` | Add a browser lifecycle and event loop. Avoid blocking startup or assuming a native window. |
| OS services | `os/win32/*`, `os/linux/*`, `os/macos/*` | Add a web implementation for logging, media, process, user, and version services, or compile out unsupported desktop-only behavior. |
| Audio | `apu/audio.cpp`, `apu/embedded_player.cpp`, `apu/driver/sdl2_driver.cpp` | Replace the SDL2_mixer driver with a browser audio implementation; handle AudioContext user-activation and suspend/resume. |
| Input | `hid/hid.cpp`, `hid/driver/sdl_hid.cpp` | Add keyboard, pointer, and Gamepad API input mapping while preserving the game's input abstraction. |
| Graphics | `gpu/video.cpp`, ImGui sources, plume link | First prove a minimal WebGPU resource, pipeline, texture, and presentation path. Then map the renderer's actual resource and synchronization needs. |
| Installer / filesystem | `install/*`, `kernel/io/file_system.cpp`, `user/paths.cpp` | Replace native dialogs and filesystem assumptions with explicit user file import and browser persistence. Do not distribute game data. |
| UI | `ui/*`, ImGui SDL2 backend | Replace or adapt the SDL2 ImGui platform backend and window lifecycle. |
| Network / update | CURL link and update checker | Decide which network features are needed in browser; use browser fetch APIs or disable optional update checks in the web build. |
| Threads / timing | `cpu/guest_thread.cpp` and app runtime | Audit thread primitives, atomics, waits, timers, and any assumptions that work cannot be suspended by the browser. |

## 3. Graphics feasibility gate

A WebGPU triangle is only a browser capability test. It does not exercise plume
or the game's renderer.

Before attempting to translate the complete renderer, the next graphics spike
should answer these questions using a tiny isolated program:

1. Can the browser backend create the required color and depth textures?
2. Can it create vertex/index buffers and bind groups with the layouts the game
   needs?
3. Can it render to an offscreen texture and present it to a canvas?
4. Can it handle depth formats, multisampling, texture formats, and resource
   lifetime patterns required by the current renderer?
5. Which current HLSL shader features can be translated to WGSL, and which need
   source changes or a translation step?
6. Can the selected browser and GPU meet the required limits?

The pinned plume revision is now inspected; it has Vulkan, Metal, and D3D12
backends but no WebGPU backend. See [`WEBGPU_BACKEND_FEASIBILITY.md`](WEBGPU_BACKEND_FEASIBILITY.md)
for the interface-level findings and recommended implementation order. The
first game-side factory boundary in `Video::CreateHostDevice()` and the plume
API compatibility gaps are mapped in
[`WEBGPU_PLUME_INTEGRATION.md`](WEBGPU_PLUME_INTEGRATION.md). Do not assume an
Emscripten port of SDL2 alone supplies a WebGPU backend.

## 4. Build-system isolation plan

The safe next build-system step is to add a browser-only CMake subproject that
does not include the desktop executable's source lists or desktop link libraries.
Only after a browser implementation exists for a source group should that group
be added to the browser target.

Suggested conceptual split:

- `unleashed_core`: platform-independent game/recompiler code.
- `unleashed_platform_native`: SDL desktop, native OS, desktop filesystem/audio.
- `unleashed_platform_web`: browser lifecycle, input, storage, audio, and WebGPU.
- `unleashed_web`: Emscripten entry point and HTML output.

These are proposed boundaries, not existing CMake targets.

## 5. Required game files and legal handling

The upstream `UnleashedRecompLib/CMakeLists.txt` generates code from
`private/default.xex` and `private/default.xexp`, and processes
`private/shader.ar`. Those files are not included here. Any eventual browser
bring-up must use game data the user has lawfully obtained. This branch must not
add or publish those files.

## 6. Completion criteria

Do not call the project a web port until all of the following are demonstrated:

- The browser-specific application target builds with Emscripten.
- A browser opens the actual application, not just the smoke-test shell.
- User-provided game data can be loaded without native filesystem APIs.
- The actual renderer presents a game frame through the browser graphics backend.
- Keyboard/gamepad input and audio work in the browser.
- At least one real gameplay scene is tested and performance is measured.

## Current verified scope

The current `web/wasm-smoke` target is an isolated C++/WebAssembly diagnostic.
Its shell contains a user-triggered WebGPU triangle test and browser input API
checks. These diagnostics do not compile the native game target, do not link
plume, and do not load game data.
