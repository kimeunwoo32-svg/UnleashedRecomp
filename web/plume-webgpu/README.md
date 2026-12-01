# plume WebGPU integration work

This directory holds patches intended for the pinned plume submodule. The
submodule is a gitlink in the parent repository, so files here do not modify
plume itself.

## Pinned source

- Repository: https://github.com/renderbag/plume
- Commit: `11926860e878e68626ea99ec88562ce2b8badc4f`

## Patch 1: browser RenderWindow

`patches/0001-emscripten-render-window.patch` adds an Emscripten-only
`plume::RenderWindow` carrying a canvas selector and pixel dimensions. The
Emscripten preprocessor branch is placed before the Linux branch so builds do
not accidentally request X11 headers when the toolchain also defines Linux
compatibility macros.

This patch is a preparation step only. It is not applied to the submodule yet.
The current device adapter does not consume RenderWindow because its command
queue and surface lifecycle are not implemented.

## Intended next integration point

A browser swapchain implementation will use the selector to create a
`WGPUSurface` with `WGPUSurfaceDescriptorFromCanvasHTMLSelector`, configure
the surface from the supplied dimensions, and implement plume's
`RenderSwapChain` acquire/present/resize lifecycle.

Before that can be built, the backend also needs a browser-safe build branch
in plume's `CMakeLists.txt` that excludes Vulkan, Metal, D3D12, X11, and native
window-system dependencies. The parent repository's existing
`web/wasm-smoke` target remains an isolated experiment and does not compile
the plume submodule.

## Applying and validating

Apply the patch only in a working copy or fork of the pinned plume source:

```sh
git checkout 11926860e878e68626ea99ec88562ce2b8badc4f
git apply 0001-emscripten-render-window.patch
```

Then compile a small translation unit including
`plume_render_interface_types.h` with the Emscripten toolchain. That compile
check has not yet been run in this repository.


## Patch 2: isolate the Emscripten backend in CMake

`patches/0002-emscripten-cmake-backend.patch` stages a browser-only source
selection. On Emscripten it excludes the native Vulkan/Metal/D3D12 source
selection and enables Emscripten's WebGPU compile/link setting. Native builds
retain their existing source selection.

The patch now selects the backend entry point, device adapter, buffer wrapper,
and format mapping files in the Emscripten source set. The companion files
live in this parent repository, not in the plume gitlink. They must be copied
into a working tree of the pinned plume revision before applying the patch.

The patch is still not a playable or complete backend. The current adapter
implements the RenderDevice interface conservatively and connects
createBuffer()/createPool() to the WebGPU buffer wrapper, but command queues,
command lists, pipelines, textures, framebuffers, synchronization, and the
canvas swapchain are not implemented. Unsupported creation calls return
nullptr. The patch has not been applied to the submodule and has not been
compile-tested.


## Format mapping prototype

- `plume_format_mapping.h/.cpp` maps exact formats from the pinned
  `plume::RenderFormat` enum to WebGPU's `WGPUTextureFormat`.
- The initial supported set is R8, RG8, RGBA8, BGRA8, R16F, RG16F,
  RGBA16F, R32F, RG32F, RGBA32F, and D32F.
- Typeless formats, three-channel formats, compressed BC formats, integer
  formats, and plume's RGBA16 UNORM are rejected rather than silently
  reinterpreted. WebGPU 1.0 does not define an RGBA16 UNORM texture format.
- The Emscripten 3.1.64 WebGPU header was checked for the enum spellings;
  this is source inspection only, not a compile or runtime test.

The mapping prototype includes the pinned plume type header and is not part
of the standalone smoke-test target. It will become part of the plume backend
source list only after the submodule integration patch is authored and
validated.


## Buffer interface prototype

- `plume_buffer.h/.cpp` adds a first concrete `plume::RenderBuffer`
  implementation for the pinned plume interface.
- GPU buffers translate plume VERTEX, INDEX, STORAGE/UNORDERED_ACCESS,
  and CONSTANT flags to WebGPU usages, with COPY_SRC/COPY_DST for transfers.
- UPLOAD heaps use a CPU staging vector and `wgpuQueueWriteBuffer` on
  `unmap()`. The upload range is honored when it is 4-byte aligned.
- DEFAULT heaps can be created but are not synchronously CPU-mappable.
- READBACK, GPU_UPLOAD, formatted buffer views, acceleration-structure
  buffers, shader-binding-table buffers, and GPU device addresses are
  explicitly unsupported in this first slice. WebGPU mapping is asynchronous,
  so plume's synchronous `map()` contract cannot safely expose readback data.
- Device and queue handles are borrowed; each created WGPUBuffer is owned and
  destroyed by the wrapper.

The code is a backend prototype only: it is not yet added to the plume
submodule's source list, has not been compiled with Emscripten, and is not
connected to `RenderDevice::createBuffer()`.


## RenderDevice, command queue, and swapchain prototypes

- plume_webgpu.h/.cpp exposes createInterface(WGPUInstance, WGPUDevice, WGPUQueue). All three WebGPU handles are borrowed; the browser host must keep them alive.
- plume_webgpu_device.h/.cpp adds a concrete plume::RenderDevice adapter. Buffer, pool, and command-queue creation paths are connected. Unsupported resources and pipelines return nullptr.
- plume_buffer.h/.cpp implements GPU buffer creation and UPLOAD staging. Non-four-byte sizes and unsupported heap/flag combinations are rejected. Staged writes are expanded to legal four-byte WebGPU copy boundaries.
- plume_command_queue.h/.cpp records command buffers and submits buffer copies through wgpuQueueSubmit. Draw, dispatch, pipeline, descriptor, texture, barrier, and other unimplemented operations mark a list unsupported; the queue refuses to submit it. WebGPU fences and semaphores are not implemented.
- plume_swapchain.h/.cpp creates a canvas-backed surface, acquires one surface texture, presents it, and supports canvas resize. WebGPU controls its internal image count and FIFO presentation; plume's requested image count and vsync toggle cannot be honored exactly.
- The device deliberately advertises no unverified optional capabilities. The swapchain is not connected to a working plume framebuffer or draw pipeline, so this still cannot render the actual game or boot gameplay.

## Applying the current source prototype

The source files remain outside the plume submodule because the parent
repository stores plume as a gitlink. In a working copy of the pinned plume
revision, copy these eight files from this directory into the plume source
root: `plume_webgpu.h/.cpp`, `plume_webgpu_device.h/.cpp`,
`plume_buffer.h/.cpp`, and `plume_format_mapping.h/.cpp`. Then apply
patches 0001 and 0002 in order. Neither patch has been applied or build-tested
here. The source list is a staging point, not proof of a successful build. The command_queue and swapchain source pairs must also be copied into the plume source root before applying patch 2.
