#include <emscripten/html5_webgpu.h>
#include <webgpu/webgpu.h>

#include <cstddef>

// Keep the tiny probe resources alive until the page is closed so queued writes
// cannot outlive the buffers they target.
static WGPUQueue probeQueue = nullptr;
static WGPUBuffer probeVertexBuffer = nullptr;
static WGPUBuffer probeIndexBuffer = nullptr;
static WGPUBuffer probeUniformBuffer = nullptr;

extern "C" const char* run_webgpu_cpp_probe() {
    // Emscripten exposes the browser's WebGPU device through this handle.
    WGPUDevice device = emscripten_webgpu_get_device();
    if (device == nullptr) {
        return "WebGPU C++ probe: no browser GPU device is available.";
    }

    probeQueue = wgpuDeviceGetQueue(device);
    if (probeQueue == nullptr) {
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
    probeVertexBuffer = wgpuDeviceCreateBuffer(device, &vertexDesc);

    WGPUBufferDescriptor indexDesc{};
    indexDesc.label = "C++ WebGPU probe indices";
    indexDesc.size = sizeof(indices);
    indexDesc.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
    probeIndexBuffer = wgpuDeviceCreateBuffer(device, &indexDesc);

    WGPUBufferDescriptor uniformDesc{};
    uniformDesc.label = "C++ WebGPU probe uniform";
    uniformDesc.size = sizeof(tint);
    uniformDesc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    probeUniformBuffer = wgpuDeviceCreateBuffer(device, &uniformDesc);

    if (probeVertexBuffer == nullptr || probeIndexBuffer == nullptr || probeUniformBuffer == nullptr) {
        return "WebGPU C++ probe: GPU buffer creation failed.";
    }

    wgpuQueueWriteBuffer(probeQueue, probeVertexBuffer, 0, vertices, sizeof(vertices));
    wgpuQueueWriteBuffer(probeQueue, probeIndexBuffer, 0, indices, sizeof(indices));
    wgpuQueueWriteBuffer(probeQueue, probeUniformBuffer, 0, tint, sizeof(tint));

    return "WebGPU C++ probe: device, queue, vertex/index/uniform buffers and uploads succeeded.";
}
