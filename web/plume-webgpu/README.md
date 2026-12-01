# plume WebGPU integration work

This directory contains a staged backend prototype and patches for the pinned plume git submodule. The parent repository stores plume as a gitlink, so edits here do not change thirdparty/plume itself.

## Pinned source

- Repository: https://github.com/renderbag/plume
- Commit: 11926860e878e68626ea99ec88562ce2b8badc4f

## Implemented prototype pieces

- plume_webgpu.h/.cpp exposes createInterface(WGPUInstance, WGPUDevice, WGPUQueue). These handles are borrowed; the browser host must keep them alive.
- plume_webgpu_device.h/.cpp provides a concrete RenderDevice adapter. createBuffer(), createPool(), and createCommandQueue() are connected.
- plume_buffer.h/.cpp creates WebGPU buffers and supports UPLOAD through CPU staging plus queueWriteBuffer. Only supported heap and usage combinations are accepted.
- plume_command_queue.h/.cpp records WebGPU command buffers, render passes, graphics-pipeline binding, vertex/index-buffer binding, non-indexed and indexed draw calls, color clears, viewport/scissor state, and buffer-to-buffer copies. Compute, descriptors, depth/stencil, texture copies, barriers, and advanced operations remain unsupported.
- plume_swapchain.h/.cpp creates a canvas WGPUSurface and uses a stable plume texture wrapper whose native WGPU surface texture is refreshed on every acquire. Framebuffers create a fresh texture view for each render pass, then the surface image is presented and released.
- plume_format_mapping.h/.cpp maps a conservative subset of plume texture formats to WebGPU formats; unsupported formats are rejected.
- plume_pipeline.h/.cpp adds restricted graphics-pipeline creation for WGSL `vs_main`/`fs_main`, one color target, supported float vertex formats, and contiguous per-vertex input slots. Unsupported states are rejected.
- plume_shader.h/.cpp adds an explicit WGSL-only RenderShader wrapper factory. It is deliberately separate from RenderDevice::createShader(), because the pinned plume shader-format enum has no WGSL value; existing UNKNOWN/DXIL/SPIR-V/Metal formats are not misinterpreted.
- shaders/basic_vertex_color.wgsl is the minimal vertex-color shader source for the first pipeline test.

## Explicit limitations

This is not a playable browser port. The first graphics path is deliberately narrow: one acquired canvas color target, WGSL shaders with fixed `vs_main`/`fs_main` entry points, no pipeline layout or bind groups, no blend/depth/stencil state, and float vertex attributes with contiguous per-vertex slots. Color clearing, viewport/scissor, indexed and non-indexed draws are wired for that slice. Device-owned texture creation, descriptors, normal plume shader-format creation, samplers, compute/raytracing, depth/stencil, texture copies, barriers, fences, semaphores, and query pools are unsupported. The standalone C++ canvas smoke test is separate from this plume adapter. Synchronous plume waits and some native memory semantics do not map directly to WebGPU.

The browser renderer has not been connected to the game's Video::CreateHostDevice() startup path. No game data is loaded, and no playable WebAssembly build exists.

## Staged CMake patches

- patches/0001-emscripten-render-window.patch adds a browser RenderWindow carrying the canvas selector and dimensions.
- patches/0002-emscripten-cmake-backend.patch selects the browser backend source files and Emscripten WebGPU compile/link flags while keeping the native source selection intact.

Both patches are staged only. They have not been applied to the plume gitlink. The `plume WebGPU adapter compile check` GitHub Actions workflow now applies them to a clean checkout of the pinned plume revision and attempts an Emscripten library build; its result must be checked before treating the adapter as compile-ready.

## Applying to a separate plume working copy

Use a separate working copy checked out at the pinned commit. Copy these sixteen files from this directory into the plume source root:

- plume_webgpu.h and plume_webgpu.cpp
- plume_webgpu_device.h and plume_webgpu_device.cpp
- plume_command_queue.h and plume_command_queue.cpp
- plume_swapchain.h and plume_swapchain.cpp
- plume_buffer.h and plume_buffer.cpp
- plume_format_mapping.h and plume_format_mapping.cpp
- plume_shader.h and plume_shader.cpp
- plume_pipeline.h and plume_pipeline.cpp

Then apply the patches in order from the plume source root:

```sh
git checkout 11926860e878e68626ea99ec88562ce2b8badc4f
git apply /path/to/0001-emscripten-render-window.patch
git apply /path/to/0002-emscripten-cmake-backend.patch
```

The CMake patch is only a source-selection scaffold. The new CI workflow is intended to discover patch, toolchain, header, and API issues. A successful library compile would still not verify browser rendering or game startup.

## Verification status

- Emscripten 3.1.64 WebGPU header enum and selected C function signatures were inspected for the format, buffer, command submission, and surface paths.
- The Emscripten 3.1.64 WebGPU C header was checked for the render-pass, buffer-binding, draw, and pipeline API signatures used by this slice.
- The GitHub Actions workflow compiles the staged plume adapter against the pinned plume revision; check its latest run for the actual compiler result.
- No browser runtime or game boot has been verified.
