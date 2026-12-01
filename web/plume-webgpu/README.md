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

This patch is a preparation step only. It is not applied to the submodule,
and no plume WebGPU backend currently consumes this type.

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

**Important:** this patch references `plume_webgpu.cpp/.h`, which do not exist
in the pinned plume tree yet. It is an integration plan in patch form, not a
buildable backend by itself. The next implementation task is to add those
files and implement the plume interfaces, beginning with device/queue/buffer
and the canvas swapchain. The patch has not been applied to the submodule and
has not been compile-tested.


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
