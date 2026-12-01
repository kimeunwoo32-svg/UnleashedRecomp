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
    if (device == nullptr) {
        return "C++ canvas renderer: Emscripten did not provide a WebGPU device.";
    }

    if (!initialized) {
        WGPUInstanceDescriptor instanceDesc{};
        instance = wgpuCreateInstance(&instanceDesc);
        if (instance == nullptr) {
            return "C++ canvas renderer: could not create a WebGPU instance.";
        }

        WGPUSurfaceDescriptorFromCanvasHTMLSelector canvasDesc{};
        canvasDesc.chain.next = nullptr;
        canvasDesc.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector;
        canvasDesc.selector = "#gpu-canvas";

        WGPUSurfaceDescriptor surfaceDesc{};
        surfaceDesc.nextInChain = &canvasDesc.chain;
        surface = wgpuInstanceCreateSurface(instance, &surfaceDesc);
        if (surface == nullptr) {
            return "C++ canvas renderer: could not create a surface for #gpu-canvas.";
        }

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
        if (queue == nullptr) {
            return "C++ canvas renderer: could not get the WebGPU queue.";
        }

        const float vertices[] = {
             0.0f,  0.72f, 0.5f,
            -0.72f, -0.62f, 0.5f,
             0.72f, -0.62f, 0.5f
        };
        const unsigned short indices[] = { 0, 1, 2 };

        WGPUBufferDescriptor vertexDesc{};
        vertexDesc.label = "C++ canvas renderer vertices";
        vertexDesc.size = sizeof(vertices);
        vertexDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
        vertexBuffer = wgpuDeviceCreateBuffer(device, &vertexDesc);

        WGPUBufferDescriptor indexDesc{};
        indexDesc.label = "C++ canvas renderer indices";
        indexDesc.size = sizeof(indices);
        indexDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
        indexBuffer = wgpuDeviceCreateBuffer(device, &indexDesc);
        if (vertexBuffer == nullptr || indexBuffer == nullptr) {
            return "C++ canvas renderer: failed to create vertex/index buffers.";
        }
        wgpuQueueWriteBuffer(queue, vertexBuffer, 0, vertices, sizeof(vertices));
        wgpuQueueWriteBuffer(queue, indexBuffer, 0, indices, sizeof(indices));

        const char* shaderCode = R"(
            struct VertexOut {
                @builtin(position) position: vec4f,
            };
            @vertex fn vertexMain(@location(0) position: vec3f) -> VertexOut {
                var output: VertexOut;
                output.position = vec4f(position, 1.0);
                return output;
            }
            @fragment fn fragmentMain() -> @location(0) vec4f {
                return vec4f(0.18, 0.58, 1.0, 1.0);
            }
        )";

        WGPUShaderModuleWGSLDescriptor wgslDesc{};
        wgslDesc.chain.next = nullptr;
        wgslDesc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
        wgslDesc.code = shaderCode;
        WGPUShaderModuleDescriptor shaderDesc{};
        shaderDesc.nextInChain = &wgslDesc.chain;
        WGPUShaderModule shader = wgpuDeviceCreateShaderModule(device, &shaderDesc);
        if (shader == nullptr) {
            return "C++ canvas renderer: WGSL shader module creation failed.";
        }

        WGPUVertexAttribute attribute{};
        attribute.format = WGPUVertexFormat_Float32x3;
        attribute.offset = 0;
        attribute.shaderLocation = 0;

        WGPUVertexBufferLayout vertexLayout{};
        vertexLayout.arrayStride = sizeof(float) * 3;
        vertexLayout.stepMode = WGPUVertexStepMode_Vertex;
        vertexLayout.attributeCount = 1;
        vertexLayout.attributes = &attribute;

        WGPUVertexState vertexState{};
        vertexState.module = shader;
        vertexState.entryPoint = "vertexMain";
        vertexState.bufferCount = 1;
        vertexState.buffers = &vertexLayout;

        WGPUColorTargetState colorTarget{};
        colorTarget.format = WGPUTextureFormat_BGRA8Unorm;
        colorTarget.writeMask = WGPUColorWriteMask_All;

        WGPUFragmentState fragmentState{};
        fragmentState.module = shader;
        fragmentState.entryPoint = "fragmentMain";
        fragmentState.targetCount = 1;
        fragmentState.targets = &colorTarget;

        WGPURenderPipelineDescriptor pipelineDesc{};
        pipelineDesc.label = "C++ canvas triangle pipeline";
        pipelineDesc.vertex = vertexState;
        pipelineDesc.fragment = &fragmentState;
        pipelineDesc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
        pipelineDesc.primitive.frontFace = WGPUFrontFace_CCW;
        pipelineDesc.primitive.cullMode = WGPUCullMode_None;
        pipelineDesc.multisample.count = 1;
        pipelineDesc.multisample.mask = 0xFFFFFFFFu;
        pipeline = wgpuDeviceCreateRenderPipeline(device, &pipelineDesc);
        wgpuShaderModuleRelease(shader);
        if (pipeline == nullptr) {
            return "C++ canvas renderer: render pipeline creation failed.";
        }

        initialized = true;
    }

    WGPUSurfaceTexture surfaceTexture{};
    wgpuSurfaceGetCurrentTexture(surface, &surfaceTexture);
    if (surfaceTexture.status != WGPUSurfaceGetCurrentTextureStatus_Success ||
        surfaceTexture.texture == nullptr) {
        return "C++ canvas renderer: surface did not provide a drawable texture.";
    }

    WGPUTextureView view = wgpuTextureCreateView(surfaceTexture.texture, nullptr);
    if (view == nullptr) {
        return "C++ canvas renderer: could not create the canvas texture view.";
    }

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
    if (encoder == nullptr) {
        wgpuTextureViewRelease(view);
        return "C++ canvas renderer: command encoder creation failed.";
    }

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &passDesc);
    if (pass == nullptr) {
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
    if (commandBuffer == nullptr) {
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

    return "C++ WebGPU canvas renderer: pipeline created and indexed triangle submitted.";
}
