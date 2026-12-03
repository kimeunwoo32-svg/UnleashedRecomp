# plume WebGPU integration work

This directory contains a staged backend prototype and patches for the pinned plume git submodule. The parent repository stores plume as a gitlink, so edits here do not change thirdparty/plume itself.

## Pinned source

- Repository: https://github.com/renderbag/plume
- Commit: 11926860e878e68626ea99ec88562ce2b8badc4f

## Implemented prototype pieces

- plume_webgpu.h/.cpp exposes createInterface(WGPUInstance, WGPUDevice, WGPUQueue). These handles are borrowed; the browser host must keep them alive.
- plume_browser_host.cpp requests an adapter compatible with the `#canvas` surface, asynchronously requests a device, and retains the instance/device/queue for the lifetime of the renderer. Its startup wait uses Emscripten Asyncify and is only compile-checked; browser startup has not been run.
- plume_webgpu_device.h/.cpp provides a concrete RenderDevice adapter. createBuffer(), createPool(), and createCommandQueue() are connected.
- plume_buffer.h/.cpp creates WebGPU buffers and supports UPLOAD through CPU staging plus queueWriteBuffer. Buffers carry WebGPU copy-source/copy-destination usage, with vertex/index/storage/uniform flags mapped conservatively.
- plume_texture.h/.cpp creates single-sample 2D color/depth textures, cube-compatible 6-layer textures, and texture views for supported exact formats. Storage/UAV and 3D textures remain unsupported.
- plume_swapchain.h/.cpp builds framebuffers over the browser surface or plume-owned color/depth textures. Render passes accept one color attachment and an optional D32 depth attachment with deferred depth clear.
- plume_bindings.h/.cpp creates samplers with nearest/linear filters, wrap/mirror/clamp addressing, LOD ranges, comparison sampling, and constrained anisotropy. It also supports descriptor sets containing single uniform/storage buffers, sampled 2D textures, and samplers, plus pipeline layouts with up to four bind groups.
- plume_command_queue.h/.cpp records WebGPU command buffers, render passes, graphics-pipeline and bind-group binding, vertex/index-buffer binding, non-indexed and indexed draws, color/depth clears, viewport/scissor state, and buffer/texture transfers. It supports single-sample 2D layer copies and aligned placed footprints. Explicit barriers are no-ops because WebGPU tracks resource hazards implicitly.
- plume_swapchain.h/.cpp creates a canvas WGPUSurface and uses a stable plume texture wrapper whose native WGPU surface texture is refreshed on every acquire. Framebuffers create a fresh texture view for each render pass, then the surface image is presented and released.
- plume_format_mapping.h/.cpp maps a conservative subset of plume texture formats to WebGPU formats; unsupported formats are rejected.
- plume_pipeline.h/.cpp creates restricted graphics pipelines with one color target, common vertex formats, per-vertex input slots, common blend operations, optional supported descriptor layouts, and D32 depth testing/static bias. Stencil, dynamic depth bias, and unsupported state are rejected.
- plume_shader.h/.cpp provides a WGSL factory and translates game SPIR-V into WGSL through the bundled Naga 30.0.2 converter before creating a browser shader module. The conversion/link path is included in CI; compatibility of the game's complete shader set is not yet verified.
- shaders/basic_vertex_color.wgsl is the minimal vertex-color shader source for the first pipeline test.

## Explicit limitations

This is **not yet a playable browser port**. The supported descriptor slice is deliberately small: each descriptor range must have a count of one, there are at most four bind groups, and push constants/root descriptors/bindless arrays are unsupported. The plume game renderer requests large texture/sampler descriptor arrays and push constants, so its current pipelines cannot be initialized through this adapter.

A Naga SPIR-V-to-WGSL translation step is now wired into the browser shader factory. This only solves the shader-language boundary: SPIR-V modules that use unsupported shader features, descriptor arrays, push constants, or physical-storage-buffer pointers can still fail conversion or WebGPU validation. The actual `shader.ar` corpus has not yet been tested.

Other unsupported features include compute/raytracing, storage textures, formatted buffer views, 3D textures, stencil, multisampling, texture resolve, and blocking GPU fence waits. Timestamp query results are placeholders. WebGPU's queue is asynchronous; the current fence/semaphore wrappers are logical ordering tokens, not completion fences.

The browser renderer factory is now selected by `Video::CreateHostDevice()` under `__EMSCRIPTEN__`, and `GameWindow` now supplies the `#canvas` selector instead of a native window handle. The root CMake third-party setup stages this backend into the pinned plume submodule. This integration has not yet been built as the complete parent application. The browser build has not yet integrated the game's generated recompilation sources, private game data, audio, input, filesystem, and main-loop paths. No game boot or playable WebAssembly build has been verified.

## Staged CMake patches

- patches/0001-emscripten-render-window.patch adds a browser RenderWindow carrying the canvas selector and dimensions.
- patches/0002-emscripten-cmake-backend.patch selects the browser backend source files and Emscripten WebGPU compile/link flags while keeping the native source selection intact.

Both patches are staged only. They have not been applied to the plume gitlink. The `plume WebGPU adapter compile check` GitHub Actions workflow now applies them to a clean checkout of the pinned plume revision and attempts an Emscripten library build; its result must be checked before treating the adapter as compile-ready.

## Applying to a separate plume working copy

Use a separate working copy checked out at the pinned commit. Copy these twenty files from this directory into the plume source root:

- plume_webgpu.h and plume_webgpu.cpp
- plume_webgpu_device.h and plume_webgpu_device.cpp
- plume_command_queue.h and plume_command_queue.cpp
- plume_swapchain.h and plume_swapchain.cpp
- plume_buffer.h and plume_buffer.cpp
- plume_format_mapping.h and plume_format_mapping.cpp
- plume_shader.h and plume_shader.cpp
- plume_pipeline.h and plume_pipeline.cpp
- plume_texture.h and plume_texture.cpp
- plume_bindings.h and plume_bindings.cpp
- link_smoke.cpp is a CI-only link check and is not copied into plume

Then apply the patches in order from the plume source root:

```sh
git checkout 11926860e878e68626ea99ec88562ce2b8badc4f
git apply /path/to/0001-emscripten-render-window.patch
git apply /path/to/0002-emscripten-cmake-backend.patch
```

The CMake patch is only a source-selection scaffold. The CI workflow builds the Rust/Naga converter for `wasm32-unknown-emscripten`, applies both plume patches, compiles the adapter, and links an HTML/WASM smoke executable against both libraries. It does not launch a browser or verify game startup.

## Verification status

- Naga 30.0.2 is compiled as a Rust static library for Emscripten and linked into the shader factory.
- The workflow checks the converter, compiles the pinned plume adapter (including the browser host translation unit), and links a minimal HTML/WASM adapter smoke executable. The smoke link intentionally omits Asyncify and does not pull the browser host startup object; it tests adapter toolchain/link compatibility, not async browser device startup, actual shader conversion, browser rendering, or game boot.
- The game renderer still requires bindless descriptor arrays, root-buffer-address access and push-constant behavior that this backend does not yet provide. No game boot has been verified.
