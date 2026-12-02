# plume WebGPU integration work

This directory contains a staged backend prototype and patches for the pinned plume git submodule. The parent repository stores plume as a gitlink, so edits here do not change thirdparty/plume itself.

## Pinned source

- Repository: https://github.com/renderbag/plume
- Commit: 11926860e878e68626ea99ec88562ce2b8badc4f

## Implemented prototype pieces

- plume_webgpu.h/.cpp exposes createInterface(WGPUInstance, WGPUDevice, WGPUQueue). These handles are borrowed; the browser host must keep them alive.
- plume_webgpu_device.h/.cpp provides a concrete RenderDevice adapter. createBuffer(), createPool(), and createCommandQueue() are connected.
- plume_buffer.h/.cpp creates WebGPU buffers and supports UPLOAD through CPU staging plus queueWriteBuffer. Buffers carry WebGPU copy-source/copy-destination usage, with vertex/index/storage/uniform flags mapped conservatively.
- plume_texture.h/.cpp creates single-sample 2D color/depth textures, cube-compatible 6-layer textures, and texture views for supported exact formats. Storage/UAV and 3D textures remain unsupported.
- plume_swapchain.h/.cpp now builds framebuffers over either the browser surface or plume-owned color/depth textures. The command list opens render passes with optional D32 depth attachments and supports a queued depth clear.
- plume_webgpu_device.cpp creates samplers with supported nearest/linear filters, wrap/mirror/clamp addressing, LOD ranges, comparison sampling, and constrained anisotropy.
- plume_command_queue.h/.cpp records WebGPU command buffers, render passes, graphics-pipeline binding, vertex/index-buffer binding, non-indexed and indexed draw calls, color clears, viewport/scissor state, and buffer-to-buffer copies. Compute, descriptors, depth/stencil passes, and texture resolve remain unsupported; buffer/texture and texture/texture copies support single-sample 2D layers and aligned placed footprints. Offscreen color targets, D32 depth attachments, and D32 depth-test pipeline states are supported. Explicit barriers are treated as no-ops because WebGPU performs implicit hazard tracking.
- plume_swapchain.h/.cpp creates a canvas WGPUSurface and uses a stable plume texture wrapper whose native WGPU surface texture is refreshed on every acquire. Framebuffers create a fresh texture view for each render pass, then the surface image is presented and released.
- plume_format_mapping.h/.cpp maps a conservative subset of plume texture formats to WebGPU formats; unsupported formats are rejected.
- plume_pipeline.h/.cpp adds restricted graphics-pipeline creation for WGSL/SPIR-V modules, one color target, common float/normalized/half-float vertex formats, per-vertex input slots, and common blend factors/operations. Pipelines with descriptor layouts, depth/stencil, or unsupported state are rejected.
- plume_shader.h/.cpp provides an explicit WGSL factory for tests and a separate SPIR-V module factory for the pinned plume shader cache. SPIR-V module creation compiles, but browser runtime acceptance is not verified.
- shaders/basic_vertex_color.wgsl is the minimal vertex-color shader source for the first pipeline test.

## Explicit limitations

This is not a playable browser port. The first graphics path is deliberately narrow: one acquired canvas color target or one plume-owned offscreen color target, WGSL fallback entry points or SPIR-V shaders with their supplied entry-point names, no pipeline layout or bind groups, D32 depth testing and static depth bias but no stencil state, and per-vertex attributes using the mapped float, half-float, normalized, and integer formats. Color clearing, viewport/scissor, indexed and non-indexed draws, common blend operations, and vertex/index buffer binding are wired for that slice. Blend-constant factors are rejected because plume has no blend-constant setter in this interface. Descriptor sets, pipeline layouts, normal DXIL/Metal shader creation, samplers, compute/raytracing, depth/stencil passes, 3D textures, storage textures, and texture resolve are unsupported. Fence/semaphore objects are logical ordering tokens on the single WebGPU queue, not blocking GPU-completion primitives; timestamp query pools return zero values. The standalone C++ canvas smoke test is separate from this plume adapter. Synchronous plume waits and native memory semantics do not map directly to WebGPU; `waitForCommandFence()` does not block.

The browser renderer has not been connected to the game's Video::CreateHostDevice() startup path. No game data is loaded, and no playable WebAssembly build exists.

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

Then apply the patches in order from the plume source root:

```sh
git checkout 11926860e878e68626ea99ec88562ce2b8badc4f
git apply /path/to/0001-emscripten-render-window.patch
git apply /path/to/0002-emscripten-cmake-backend.patch
```

The CMake patch is only a source-selection scaffold. The new CI workflow is intended to discover patch, toolchain, header, and API issues. A successful library compile would still not verify browser rendering or game startup.

## Verification status

- The Emscripten 3.1.64 WebGPU C header was checked for the render-pass, buffer-binding, draw, pipeline, texture, view, and copy APIs used by this slice.
- GitHub Actions has successfully compiled the texture allocation, sampler, transfer, offscreen framebuffer, and depth-pass code against the pinned plume revision. The latest single-resource bind-group and pipeline-layout integration is being checked by the same workflow.
- Compilation does not prove that a browser accepts SPIR-V shader modules; no browser runtime or game boot has been verified.
