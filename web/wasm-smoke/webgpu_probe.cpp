#include <emscripten/html5_webgpu.h>
#include <webgpu/webgpu.h>

#include <cstddef>

extern "C" const char* run_webgpu_cpp_probe() {
    // Emscripten exposes the browser's WebGPU device through this handle.
    WGPUDevice device = emscripten_webgpu_get_device();
    if (device == nullptr) {
        return "WebGPU C++ probe: no browser GPU device is available.";
    }

    WGPUQueue queue = wgpuDeviceGetQueue(device);
    if (queue == nullptr) {
        return "WebGPU C++ probe: could not acquire the device queue.";
    }

    const float vertices[] = {
         0.0f,  0.72f, 0.5f,
        -0.72f, -0.62f, 0.5f,
         0.72f, -0.62f, 0.5f
    };
    const unsigned short indices[] = { 0, 1, 2 };
    const float tint[] = { 0.18f, 0.58f, 1.0f, 1.0f };

    WGPUBufferDescriptor vertexDesc{};
    vertexDesc.label = "C++ WebGPU probe vertices";
    vertexDesc.size = sizeof(vertices);
    vertexDesc.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    WGPUBuffer vertexBuffer = wgpuDeviceCreateBuffer(device, &vertexDesc);

    WGPUBufferDescriptor indexDesc{};
    indexDesc.label = "C++ WebGPU probe indices";
    indexDesc.size = sizeof(indices);
    indexDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
    WGPUBuffer indexBuffer = wgpuDeviceCreateBuffer(device, &indexDesc);

    WGPUBufferDescriptor uniformDesc{};
    uniformDesc.label = "C++ WebGPU probe uniform";
    uniformDesc.size = sizeof(tint);
    uniformDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    WGPUBuffer uniformBuffer = wgpuDeviceCreateBuffer(device, &uniformDesc);

    if (vertexBuffer == nullptr || indexBuffer == nullptr || uniformBuffer == nullptr) {
        if (vertexBuffer != nullptr) {
            wgpuBufferDestroy(vertexBuffer);
            wgpuBufferRelease(vertexBuffer);
        }
        if (indexBuffer != nullptr) {
            wgpuBufferDestroy(indexBuffer);
            wgpuBufferRelease(indexBuffer);
        }
        if (uniformBuffer != nullptr) {
            wgpuBufferDestroy(uniformBuffer);
            wgpuBufferRelease(uniformBuffer);
        }
        wgpuQueueRelease(queue);
        return "WebGPU C++ probe: GPU buffer creation failed.";
    }

    wgpuQueueWriteBuffer(queue, vertexBuffer, 0, vertices, sizeof(vertices));
    wgpuQueueWriteBuffer(queue, indexBuffer, 0, indices, sizeof(indices));
    wgpuQueueWriteBuffer(queue, uniformBuffer, 0, tint, sizeof(tint));

    wgpuBufferDestroy(vertexBuffer);
    wgpuBufferDestroy(indexBuffer);
    wgpuBufferDestroy(uniformBuffer);
    wgpuBufferRelease(vertexBuffer);
    wgpuBufferRelease(indexBuffer);
    wgpuBufferRelease(uniformBuffer);
    wgpuQueueRelease(queue);

    return "WebGPU C++ probe: device, queue, vertex/index/uniform buffers and uploads succeeded.";
}
