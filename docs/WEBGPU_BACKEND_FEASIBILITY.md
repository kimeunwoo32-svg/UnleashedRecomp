# WebGPU Backend Feasibility Notes

This analysis uses the exact plume submodule revision pinned by this repository:
`11926860e878e68626ea99ec88562ce2b8badc4f` (the `thirdparty/plume`
gitlink), not the moving upstream default branch.

## Finding

**The pinned plume revision has no WebGPU backend.** Its CMake source list always
builds `plume_vulkan.cpp`, adds `plume_metal.cpp` on Apple, and adds
`plume_d3d12.cpp` on Windows. It has no Emscripten/WebGPU source-selection
branch. The current repository's `thirdparty/CMakeLists.txt` adds this plume
submodule directly to the native dependency graph.

The smoke test now has two independent WebGPU probes. The browser shell's
JavaScript diagnostic exercises WGSL, vertex/index buffers, a uniform bind
group, a depth texture, and an indexed draw. Separately, `webgpu_probe.cpp`
uses Emscripten's WebGPU C API from C++ to obtain the browser device/queue,
create vertex/index/uniform buffers, and upload data. The separate `webgpu_canvas_renderer.cpp` experiment additionally attempts to
create a canvas surface, build a WGSL render pipeline, and submit one indexed
draw from C++. It is a minimal bring-up test, not a plume backend, and does not
prove that the game's renderer is browser-compatible. Execution in a real
browser and the Emscripten CI build still need verification.

## Existing abstraction: useful, but not sufficient

The pinned `plume_render_interface.h` defines a backend-neutral C++ interface
for devices, resources, pipelines, command lists, queues, fences, semaphores,
and swapchains. That is a useful seam for a new backend.

However, the interface is not a thin wrapper around a simple draw call. Among
other things, it exposes:

- mapped buffers and device addresses;
- texture views, formatted buffer views, samplers, descriptor sets, and pipeline layouts;
- explicit resource barriers and command-list submission;
- fences, semaphores, swapchain acquire/present, and resize handling;
- compute dispatch, query pools, and acceleration-structure/ray-tracing operations.

A WebGPU implementation would need to define the supported subset and make
unsupported operations explicit. In particular, do not assume WebGPU can
directly reproduce every Vulkan/D3D12 capability represented by the interface.
The actual game's use of each operation still needs to be audited before
choosing a compatibility strategy.

## Shader pipeline mismatch

The current pinned plume build selects native graphics backends, while the game
renderer includes generated HLSL-derived SPIR-V headers and, on the D3D12 path,
DXIL headers. The browser backend would need a deliberate shader path that
produces WGSL or another browser-supported representation and preserves the
shader semantics expected by the game. Merely compiling the existing HLSL to
SPIR-V does not make those binaries usable as WebGPU shader modules.

## Recommended implementation order

1. Keep the current native plume target and its submodule untouched.
2. Add a separate browser backend target or a dedicated WebGPU renderer module;
   do not compile the Vulkan implementation into an Emscripten target.
3. Start with a minimal vertical slice: device creation, canvas presentation,
   one color texture, one depth texture, vertex/index buffers, one graphics
   pipeline, and one draw.
4. Extend that slice with the exact texture formats, descriptor layouts,
   synchronization, and render-pass behavior found in `gpu/video.cpp`.
5. Audit every renderer call to compute, query pools, device addresses, and
   acceleration structures. Implement, replace, or explicitly disable each
   feature before attempting a real game frame.
6. Add shader conversion/translation and compare output against the native
   renderer using legally obtained game data.

## Current conclusion

A WebGPU backend is a substantial renderer project, not a CMake toggle. The
existing RHI interface offers a starting contract, but browser presentation,
shader translation, synchronization, and feature compatibility remain
unimplemented. No playable WebAssembly build is claimed by this document.
