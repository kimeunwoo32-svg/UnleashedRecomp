# Experimental Browser Port Status

This document tracks a private browser-port experiment on the `web-port-experiment` branch.
It is not an upstream contribution.

## Current status

- [x] Create an isolated `web-port-experiment` branch.
- [x] Inspect the repository's top-level CMake configuration and build guide.
- [x] Add an isolated Emscripten smoke-test target and custom browser shell.
- [x] Add a GitHub Actions workflow to compile the smoke test (first CI run still needs verification).
- [x] Add a WebGPU WGSL triangle diagnostic and browser keyboard/Gamepad API checks to the isolated test shell.
- [x] Bridge browser arrow-key state into the C++ WebAssembly smoke-test loop.
- [x] Expand the standalone WebGPU diagnostic to cover vertex/index buffers, an explicit uniform bind-group layout, a depth texture, and an indexed draw.
- [x] Add a C++ Emscripten WebGPU C-API probe that obtains the browser device/queue, creates vertex/index/uniform buffers, and uploads data (not yet a renderer or presentation path).
- [x] Add an experimental C++ WebGPU canvas path that creates a canvas surface, WGSL render pipeline, and submits an indexed triangle draw; browser execution/build still unverified.
- [x] Map the native source groups, desktop-only dependencies, shader build steps, and proposed browser platform boundaries in `docs/WEB_PORTING_ARCHITECTURE.md`.
- [x] Inspect the exact pinned plume submodule revision and document the WebGPU backend gap in `docs/WEBGPU_BACKEND_FEASIBILITY.md`.
- [x] Map the existing game-side renderer factory boundary in `Video::CreateHostDevice()` and document the pinned plume API gaps and staged WebGPU backend plan in `docs/WEBGPU_PLUME_INTEGRATION.md`.
- [x] Add an isolated plume/WebGPU compatibility-policy prototype for common formats, buffer usages, and conservative unsupported-feature flags.
- [x] Add a reusable C++ `CanvasSurface` helper for WebGPU surface configuration, resize, texture acquisition, presentation, and resource release; it is not yet a plume swapchain.
- [x] Add a plume-type-aware texture-format mapping prototype for the pinned plume revision; unsupported formats are rejected instead of silently converted.
- [x] Add a first concrete `plume::RenderBuffer` implementation prototype with WebGPU usage translation and staged uploads for `UPLOAD` heaps.
- [x] Add a concrete `plume::RenderDevice` adapter and `RenderInterface` factory; `createBuffer()`, `createPool()`, and `createCommandQueue()` connect to the prototypes.
- [x] Add a limited `RenderCommandQueue`/`RenderCommandList` implementation that records and submits buffer-to-buffer copies through WebGPU; unsupported draw/compute/descriptor/barrier commands cause list submission to be rejected.
- [x] Add a canvas-backed plume `RenderSwapChain` prototype with surface acquisition, presentation, and resize handling; WebGPU controls its internal image count and FIFO mode.
- [x] Update the staged plume CMake patch to select the browser entry, device, command queue, swapchain, buffer, and format-mapping sources.
- [ ] Complete command-list rendering and compute operations, including WebGPU render-pass recording, graphics/compute pipelines, and submission.
- [ ] Implement WebGPU textures, descriptors, framebuffers, and synchronization.
- [ ] Replace platform-specific startup, filesystem, input, audio, and windowing code.
- [ ] Implement a browser graphics backend for the actual game renderer (the current WebGPU triangle is only a standalone diagnostic).
- [ ] Validate a minimal boot path using legally obtained game data supplied by the user.
- [ ] Profile performance and streaming behavior in a browser.

No playable WebAssembly build exists yet.

## Architecture map

See [`WEB_PORTING_ARCHITECTURE.md`](WEB_PORTING_ARCHITECTURE.md) for the source-group map and the proposed separation between platform-independent code, native services, and browser services. See [`WEBGPU_BACKEND_FEASIBILITY.md`](WEBGPU_BACKEND_FEASIBILITY.md) for the pinned plume revision analysis and concrete WebGPU backend blockers, and [`WEBGPU_PLUME_INTEGRATION.md`](WEBGPU_PLUME_INTEGRATION.md) for the game-side factory boundary and staged backend plan.

## Why this is not a one-switch WebAssembly build

The current top-level `CMakeLists.txt` requires `VCPKG_ROOT`, sets C++20, and adds the existing third-party, tools, game-library, and application subprojects. The documented build guide describes native Windows, Linux, and macOS builds; it does not document an Emscripten target.

A browser build will need explicit replacements or browser-compatible implementations for native platform services. In particular, a graphics backend compatible with WebGPU (or WebGL 2, if the renderer can support it) must be designed rather than assuming the native Vulkan, Direct3D, or Metal paths will run in a browser.

Browser execution also changes important runtime assumptions:

- Browser pages cannot use native desktop file dialogs or unrestricted local filesystem access.
- User-provided game files need an explicit browser-compatible import and persistent-storage strategy.
- Input must be mapped through browser keyboard and Gamepad APIs.
- Audio must follow browser audio-context activation rules.
- Long-running work and asset streaming must not block the browser's main thread.
- WebAssembly memory limits, startup time, and GPU resource limits need to be measured on real target devices.

## Required game data

The upstream build guide identifies `default.xex`, `default.xexp`, and `shader.ar` as required inputs under `UnleashedRecompLib/private/`. These are not included in this repository. A test build must use files obtained from the user's own legally acquired game copy; this experiment will not add or distribute game assets.

## Proposed implementation sequence

1. **Build-system discovery:** identify every native-only dependency and all platform-specific source selection points.
2. **Browser shell:** create an Emscripten entry point, HTML shell, and browser lifecycle handling without changing the native targets.
3. **Platform abstraction:** isolate window creation, input, audio, file access, timing, and threading behind interfaces.
4. **Graphics feasibility:** prototype a small renderer path and verify required shader features before attempting the full game renderer.
5. **Asset pipeline:** load user-imported game data asynchronously and persist it with browser storage where appropriate.
6. **Incremental bring-up:** boot the application, load a minimal scene, then test streaming and gameplay.

Each stage should be independently buildable and tested. Do not label the project a working web port until a real browser build boots and renders the game.

## Upstream project policy

The upstream README states that the project team does not use generative AI in development and will blanket-ban pull requests developed using AI. This branch is therefore for the repository owner's private experiment only; this work should not be submitted as an upstream pull request.
