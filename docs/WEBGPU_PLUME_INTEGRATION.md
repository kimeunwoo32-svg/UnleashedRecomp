# WebGPU integration plan for plume

This document records the first real integration boundary found in the pinned
UnleashedRecomp and plume sources. It is a design/porting note, not a completed
WebGPU backend.

## 1. Game-side factory boundary

The first game-side integration point is
`UnleashedRecomp/gpu/video.cpp`, in `Video::CreateHostDevice()`.

The current flow is:

1. Initialize the desktop `GameWindow`.
2. Build a list of renderer factory function pointers.
3. Call a factory to obtain `std::unique_ptr<plume::RenderInterface>`.
4. Call `RenderInterface::createDevice()`.
5. Query device capabilities and formats.
6. Create DIRECT and COPY command queues, command lists, fences, query pools,
   semaphores, and finally the swap chain.

The current factory list contains Vulkan and, on Windows, D3D12. A browser
implementation cannot simply be added as another factory yet: the existing
function is tightly coupled to a native `RenderWindow`, native window
initialization, native crash-retry logic, and the desktop swap-chain lifecycle.
A prototype `plume_webgpu::Interface` now exists in `web/plume-webgpu`, but it
is not yet constructed by this game-side factory.

The web path needs a separate window/surface abstraction and a conditional
factory branch. The native factory order and behavior must remain unchanged.

## 2. Plume interface surface area

The pinned plume interface at
`renderbag/plume@11926860e878e68626ea99ec88562ce2b8badc4f` is substantially
larger than the C++ WebGPU triangle experiment.

A WebGPU backend must implement the central interfaces, including:

- `RenderInterface` and `RenderDevice`
- `RenderCommandQueue`, `RenderCommandList`, `RenderSwapChain`
- `RenderBuffer`, `RenderTexture`, `RenderTextureView`, `RenderFramebuffer`
- `RenderShader`, `RenderPipeline`, `RenderPipelineLayout`
- `RenderDescriptorSet`, `RenderSampler`
- `RenderCommandFence`, `RenderCommandSemaphore`, `RenderQueryPool`

The game-side initialization immediately requests both DIRECT and COPY queues,
fences, query pools, semaphores, and a swap chain. The current prototype can
create a command queue and a canvas swap chain, and can submit buffer-copy
command lists. It does not yet create fences, semaphores, query pools, graphics
pipelines, framebuffers, or game draw commands, so it is not enough to satisfy
the existing `CreateHostDevice()` flow.

## 3. Main compatibility gaps

| Plume feature | WebGPU mapping / concern |
|---|---|
| HLSL shader binaries | Current plume interface shader formats are UNKNOWN, DXIL, SPIR-V, and METAL. WebGPU requires WGSL or a supported translation pipeline; the existing embedded shader headers cannot be passed directly to WebGPU. |
| Device addresses | `RenderBuffer::getDeviceAddress()` and root descriptors do not have a direct general WebGPU equivalent. Usage must be audited and redesigned. |
| Descriptor indexing / bindless | Plume exposes descriptor sets and device capability flags for descriptor indexing. WebGPU binding arrays and limits differ; game shader resource indexing needs a dedicated compatibility design. |
| Command fences and semaphores | WebGPU queue completion is asynchronous and does not expose native binary semaphores/fences with identical semantics. The backend needs a completion model compatible with plume's queue synchronization calls. |
| Compute and ray tracing | Plume exposes compute dispatch and ray-tracing pipelines/acceleration structures. These capabilities cannot be assumed available in the browser backend and must be audited or disabled where unused. |
| Query pools / timestamps | Browser timestamp-query support is optional and permission/feature dependent. Query-pool behavior needs capability gating. |
| Swap chain | WebGPU canvas surfaces have browser-managed acquisition/presentation and resize behavior. This differs from plume's indexed swap-chain texture and acquire/present semaphore contract. |
| Resource mapping | WebGPU buffer mapping has usage and asynchronous constraints that differ from unrestricted native mapped-memory expectations. Upload/readback paths need explicit staging and lifetime rules. |

## 4. Implementation sequence and current progress

1. Keep the current native renderer unchanged. (Done for this private experiment.)
2. Prepare a browser-only plume source selection and RenderWindow patch. (Patch artifacts exist; they are not applied to the gitlink.)
3. Implement the first backend vertical slice. (Partial: a RenderDevice/RenderInterface adapter, buffer creation, upload staging, buffer-copy command submission, and a canvas RenderSwapChain prototype now exist.)
4. Add textures, texture views, samplers, descriptor layouts/sets, framebuffers, render passes, depth, and real barriers. (Not implemented.)
5. Add synchronization/query behavior required by the game. (Not implemented; WebGPU async completion needs a plume-compatible design.)
6. Translate or regenerate the game's shader set as WGSL and audit every shader feature. (Not implemented; native SPIR-V/DXIL binaries are not accepted by the current adapter.)
7. Add a web-specific renderer factory and browser window lifecycle in Video::CreateHostDevice(). (Not implemented.)
8. Audit the rest of the game renderer and browser platform layer before attempting to boot a scene. (Not implemented.)

## 5. Browser platform patch preparation

The parent repository now contains
`web/plume-webgpu/patches/0001-emscripten-render-window.patch`, targeting
the pinned plume revision. It adds an Emscripten-specific `RenderWindow`
containing a canvas selector and pixel dimensions, with the preprocessor
branch ahead of Linux/X11 handling.

This is a patch artifact only: the parent repository stores plume as a
submodule gitlink, so the patch has not been applied to plume and does not
change the checked-out submodule revision. The patch still needs an
Emscripten compile check in a plume working copy.

## 5. First compatibility-layer prototype

The isolated smoke target now contains `plume_webgpu_compat.h/.cpp`. This is
an initial adapter-policy slice, not an implementation of `plume::RenderDevice`.

It currently:

- Maps a conservative set of common color/depth formats to WebGPU formats.
- Explicitly rejects formats with no direct WebGPU equivalent in this subset
  (including three-channel 32-bit float textures and D16 depth).
- Maps a limited set of buffer intents to WebGPU usage flags.
- Rejects mapping combinations that violate WebGPU's MAP_READ/MAP_WRITE usage
  restrictions.
- Advertises a conservative capability policy: no ray tracing, device
  addresses, descriptor indexing, or native-style binary semaphores.

The format vocabulary is intentionally separate from plume's public enum for
now. The pinned plume header has no Emscripten `RenderWindow` definition, so
including the full plume interface in the current Emscripten smoke target is
not yet possible without a coordinated submodule change.

## 6. Current status

The private prototype under `web/plume-webgpu/` now includes:

- A RenderInterface/RenderDevice adapter that borrows the browser's WebGPU instance, device, and queue.
- WebGPU buffer creation, with staging uploads for plume UPLOAD heaps.
- A limited command queue that records and submits buffer-to-buffer copies; unsupported draw/compute/render-pass operations cause submission to be rejected.
- A canvas-backed RenderSwapChain prototype with surface texture acquisition, present, and resize.
- Conservative texture-format mapping and a staged browser-only CMake source-selection patch.

The remaining gaps are decisive: there are no usable graphics pipelines, shaders, descriptors, framebuffers, render-pass draws, native-to-WGSL shader translation, complete synchronization, or game factory wiring. The prototype cannot currently render an Unleashed scene or produce a playable browser build.

The parent repository still stores plume as a gitlink. The patches and companion files have not been applied to the pinned plume submodule. No Emscripten compiler was available for a build check, and no browser execution is verified.

The isolated `web/wasm-smoke` target remains separate from the actual game and plume backend.
