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
fences, query pools, semaphores, and a swap chain. A backend that only implements
the triangle draw path is therefore not enough to satisfy the existing
`CreateHostDevice()` flow.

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

## 4. Recommended implementation sequence

1. Keep the current native renderer unchanged.
2. Create a browser-only plume backend target in the plume source/submodule
   (or a maintained fork of that submodule); do not add Emscripten flags to the
   desktop backend.
3. Implement and test a minimal backend vertical slice:
   device, queue, buffer, shader, graphics pipeline, command list, canvas
   surface, and present.
4. Add textures, texture views, samplers, descriptor layouts/sets, depth,
   barriers, and staging uploads.
5. Add the synchronization/query behavior needed by the actual game renderer.
6. Translate or regenerate the game's shader set as WGSL and audit every
   shader feature.
7. Only then add a web-specific renderer factory and browser window lifecycle
   in `Video::CreateHostDevice()`.
8. Audit the rest of the game renderer for unsupported capabilities before
   attempting to boot a scene.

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

The isolated `web/wasm-smoke` experiment has a C++ WebGPU C-API resource probe,
a minimal C++ canvas rendering experiment, and the compatibility-policy
prototype described above. It still does not link plume or the UnleashedRecomp
game target. No browser build or runtime result is claimed here.
The first confirmed game-side factory boundary is documented above; the
plume backend itself remains unimplemented.
