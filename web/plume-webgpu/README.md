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
