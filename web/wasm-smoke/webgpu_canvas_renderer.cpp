#include <emscripten/html5_webgpu.h>
#include <webgpu/webgpu.h>

extern "C" const char* run_webgpu_cpp_canvas_renderer() {
    static WGPUInstance instance = nullptr;
    static WGPUSurface surface = nullptr;
    static WGPURenderPipeline pipeline = nullptr;
    static WGPUBuffer vertexBuffer = nullptr;
    static WGPUBuffer indexBuffer = nullptr;
    static WGPUQueue queue = nullptr;
    static bool initialized = false;

    WGPUDevice device = emscripten_webgpu_get_device();
    if (!device) return "C++ canvas renderer: Emscripten did not provide a WebGPU device.";

    if (!initialized) {
        WGPUInstanceDescriptor instanceDesc{};
        instance = wgpuCreateInstance(&instanceDesc);
        if (!instance) return "C++ canvas renderer: could not create a WebGPU instance.";

        WGPUSurfaceDescriptorFromCanvasHTMLSelector canvasDesc{};
        canvasDesc.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector;
        canvasDesc.selector = "#gpu-canvas";
        WGPUSurfaceDescriptor surfaceDesc{};
        surfaceDesc.nextInChain = &canvasDesc.chain;
        surface = wgpuInstanceCreateSurface(instance, &surfaceDesc);
        if (!surface) return "C++ canvas renderer: could not create #gpu-canvas surface.";

        WGPUSurfaceConfiguration surfaceConfig{};
        surfaceConfig.device = device;
        surfaceConfig.format = WGPUTextureFormat_BGRA8Unorm;
        surfaceConfig.usage = WGPUTextureUsage_RenderAttachment;
        surfaceConfig.alphaMode = WGPUCompositeAlphaMode_Auto;
        surfaceConfig.width = 720;
        surfaceConfig.height = 220;
        surfaceConfig.presentMode = WGPUPresentMode_Fifo;
        wgpuSurfaceConfigure(surface, &surfaceConfig);

        queue = wgpuDeviceGetQueue(device);
        if (!queue) return "C++ canvas renderer: could not get the WebGPU queue.";

        // Each vertex is position.xy followed by color.rgba (six float32 values).
        const float vertices[] = {
             0.00f,  0.72f, 1.00f, 0.18f, 0.18f, 1.0f,
            -0.72f, -0.62f, 0.18f, 1.00f, 0.30f, 1.0f,
             0.72f, -0.62f, 0.18f, 0.48f, 1.00f, 1.0f
        };
        const uint16_t indices[] = { 0, 1, 2 };

        WGPUBufferDescriptor vertexDesc{};
        vertexDesc.label = "vertex-color triangle vertices";
        vertexDesc.size = sizeof(vertices);
        vertexDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
        vertexBuffer = wgpuDeviceCreateBuffer(device, &vertexDesc);

        WGPUBufferDescriptor indexDesc{};
        indexDesc.label = "triangle indices";
        indexDesc.size = sizeof(indices);
        indexDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
        indexBuffer = wgpuDeviceCreateBuffer(device, &indexDesc);
        if (!vertexBuffer || !indexBuffer)
            return "C++ canvas renderer: failed to create vertex/index buffers.";
        wgpuQueueWriteBuffer(queue, vertexBuffer, 0, vertices, sizeof(vertices));
        wgpuQueueWriteBuffer(queue, indexBuffer, 0, indices, sizeof(indices));

        const char* shaderCode = R"(
            struct VertexInput {
                @location(0) position: vec2<f32>,
                @location(1) color: vec4<f32>,
            };
            struct VertexOutput {
                @builtin(position) position: vec4<f32>,
                @location(0) color: vec4<f32>,
            };
            @vertex fn vs_main(input: VertexInput) -> VertexOutput {
                var output: VertexOutput;
                output.position = vec4<f32>(input.position, 0.0, 1.0);
                output.color = input.color;
                return output;
            }
            @fragment fn fs_main(input: VertexOutput) -> @location(0) vec4<f32> {
                return input.color;
            }
        )";

        WGPUShaderModuleWGSLDescriptor wgslDesc{};
        wgslDesc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
        wgslDesc.code = shaderCode;
        WGPUShaderModuleDescriptor shaderDesc{};
        shaderDesc.nextInChain = &wgslDesc.chain;
        WGPUShaderModule shader = wgpuDeviceCreateShaderModule(device, &shaderDesc);
        if (!shader) return "C++ canvas renderer: WGSL shader module creation failed.";

        WGPUVertexAttribute attributes[2]{};
        attributes[0].format = WGPUVertexFormat_Float32x2;
        attributes[0].offset = 0;
        attributes[0].shaderLocation = 0;
        attributes[1].format = WGPUVertexFormat_Float32x4;
        attributes[1].offset = sizeof(float) * 2;
        attributes[1].shaderLocation = 1;

        WGPUVertexBufferLayout vertexLayout{};
        vertexLayout.arrayStride = sizeof(float) * 6;
        vertexLayout.stepMode = WGPUVertexStepMode_Vertex;
        vertexLayout.attributeCount = 2;
        vertexLayout.attributes = attributes;

        WGPUVertexState vertexState{};
        vertexState.module = shader;
        vertexState.entryPoint = "vs_main";
        vertexState.bufferCount = 1;
        vertexState.buffers = &vertexLayout;

        WGPUColorTargetState colorTarget{};
        colorTarget.format = WGPUTextureFormat_BGRA8Unorm;
        colorTarget.writeMask = WGPUColorWriteMask_All;
        WGPUFragmentState fragmentState{};
        fragmentState.module = shader;
        fragmentState.entryPoint = "fs_main";
        fragmentState.targetCount = 1;
        fragmentState.targets = &colorTarget;

        WGPURenderPipelineDescriptor pipelineDesc{};
        pipelineDesc.label = "C++ vertex-color triangle pipeline";
        pipelineDesc.vertex = vertexState;
        pipelineDesc.fragment = &fragmentState;
        pipelineDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
        pipelineDesc.primitive.frontFace = WGPUFrontFace_CCW;
        pipelineDesc.primitive.cullMode = WGPUCullMode_None;
        pipelineDesc.multisample.count = 1;
        pipelineDesc.multisample.mask = 0xFFFFFFFFu;
        pipeline = wgpuDeviceCreateRenderPipeline(device, &pipelineDesc);
        wgpuShaderModuleRelease(shader);
        if (!pipeline) return "C++ canvas renderer: render pipeline creation failed.";
        initialized = true;
    }

    WGPUSurfaceTexture surfaceTexture{};
    wgpuSurfaceGetCurrentTexture(surface, &surfaceTexture);
    if (surfaceTexture.status != WGPUSurfaceGetCurrentTextureStatus_Success ||
        !surfaceTexture.texture)
        return "C++ canvas renderer: surface did not provide a drawable texture.";

    WGPUTextureView view = wgpuTextureCreateView(surfaceTexture.texture, nullptr);
    if (!view) return "C++ canvas renderer: could not create canvas texture view.";

    WGPURenderPassColorAttachment colorAttachment{};
    colorAttachment.view = view;
    colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
    colorAttachment.loadOp = WGPULoadOp_Clear;
    colorAttachment.storeOp = WGPUStoreOp_Store;
    colorAttachment.clearValue = { 0.025, 0.04, 0.075, 1.0 };
    WGPURenderPassDescriptor passDesc{};
    passDesc.colorAttachmentCount = 1;
    passDesc.colorAttachments = &colorAttachment;

    WGPUCommandEncoderDescriptor encoderDesc{};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(device, &encoderDesc);
    if (!encoder) {
        wgpuTextureViewRelease(view);
        return "C++ canvas renderer: command encoder creation failed.";
    }
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
    if (!pass) {
        wgpuCommandEncoderRelease(encoder);
        wgpuTextureViewRelease(view);
        return "C++ canvas renderer: render pass creation failed.";
    }

    wgpuRenderPassEncoderSetPipeline(pass, pipeline);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertexBuffer, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetIndexBuffer(pass, indexBuffer, WGPUIndexFormat_Uint16, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(pass, 3, 1, 0, 0, 0);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBuffer commandBuffer = wgpuCommandEncoderFinish(encoder, nullptr);
    if (!commandBuffer) {
        wgpuRenderPassEncoderRelease(pass);
        wgpuCommandEncoderRelease(encoder);
        wgpuTextureViewRelease(view);
        return "C++ canvas renderer: command buffer creation failed.";
    }
    wgpuQueueSubmit(queue, 1, &commandBuffer);
    wgpuSurfacePresent(surface);

    wgpuCommandBufferRelease(commandBuffer);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);
    wgpuTextureViewRelease(view);
    return "C++ WebGPU vertex-color pipeline: indexed triangle submitted.";
}
