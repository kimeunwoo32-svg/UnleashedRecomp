# WebGPU graphics-pipeline bring-up plan

This is the next implementation gate for the experimental browser backend. It is a design/compatibility note, not an implemented graphics pipeline.

## Current verified boundary

The browser prototype has a plume-facing device, buffer, limited copy command list, and canvas swapchain. The command list deliberately rejects draw calls, pipeline binding, vertex/index buffer binding, framebuffer binding, and render-pass operations. The device returns null for shader, sampler, descriptor-set, pipeline-layout, graphics-pipeline, texture, and framebuffer creation. Therefore the current swapchain cannot display a plume-rendered frame.

## Required vertical slice

Implement and validate one small path before attempting the game's full renderer:

1. **WGSL shader module**: add a browser-only shader source contract. The current plume shader formats are UNKNOWN, DXIL, SPIR-V, and Metal; none should be passed to WebGPU as if they were WGSL. Define an explicit WGSL format or a controlled HLSL-to-WGSL translation step. Reject all other formats.
2. **Pipeline layout**: map only supported bind-group layouts and push-constant-free layouts initially. WebGPU does not provide native Vulkan/D3D12-style push constants in the baseline API; emulate them with explicitly declared uniform buffers only when the plume layout can be represented without changing shader semantics.
3. **Graphics pipeline**: map vertex attributes/buffer strides, primitive topology, front-face/cull mode, depth/stencil state, multisample state, and color targets. Reject unsupported blend, format, sample-count, or vertex-layout combinations rather than silently approximating them.
4. **Framebuffer/render pass**: bind the currently acquired surface texture view as a render attachment; support a single color target first. Add depth only after a plume texture implementation can create a compatible depth attachment.
5. **Command recording**: implement begin/end render pass, pipeline bind, vertex/index buffers, viewport/scissor, clear, and draw calls. Keep copy commands working. A command list containing an unsupported operation must remain non-submittable.
6. **Present**: submit the completed command buffer, then present the acquired surface texture. Surface acquisition/presentation must be ordered with the render pass and must release transient views correctly.

## Important API constraints

- WebGPU validation is asynchronous in many implementations. Install uncaptured-error/device-lost reporting in the browser host and surface validation failures in the smoke-test UI.
- Surface textures are transient and may only be used for the frame in which they were acquired.
- WebGPU buffer and texture usage flags must be declared at creation; plume resource usage needs an explicit compatibility mapping.
- Queue submission is asynchronous. The current plume interface has synchronous fence/wait methods, so do not pretend those are implemented until an async completion bridge or a safe frame-latency strategy exists.
- A plume RenderTextureView wrapper must retain the actual WGPUTextureView and validate dimensions, format, mip, array layer, and usage before attaching it.
- Browser WGSL shader modules require WGSL text. SPIR-V/DXIL binaries cannot be treated as WGSL source.

## Test acceptance criteria

Before connecting this path to Video::CreateHostDevice():

- Build the separate plume working copy at the exact pinned plume commit with Emscripten 3.1.64.
- Run a browser test that clears the canvas and draws an indexed triangle through plume::RenderDevice and plume::RenderCommandQueue, not through the standalone diagnostic JavaScript renderer.
- Exercise resize, repeated acquire/submit/present, unsupported shader rejection, and device-loss/error reporting.
- Confirm the native Vulkan/D3D12/Metal build selection is unchanged.
- Record actual CI and browser test results; source inspection alone is not a build pass.

## Next implementation order

Start with a WGSL-only RenderShader and a minimal single-color RenderGraphicsPipeline with no descriptors, no push constants, no depth, and one vertex buffer. Then implement a one-color render pass over the swapchain texture. Expand features only after that end-to-end test passes.

This document does not claim that any of these graphics-pipeline steps have been implemented or tested.
