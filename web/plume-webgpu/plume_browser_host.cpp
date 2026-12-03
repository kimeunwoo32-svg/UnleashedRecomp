#include "plume_webgpu.h"

#include <emscripten.h>

#include <string>

namespace plume_webgpu {
namespace {

struct AdapterRequest {
    bool completed = false;
    WGPUAdapter adapter = nullptr;
    std::string message;
};

struct DeviceRequest {
    bool completed = false;
    WGPUDevice device = nullptr;
    std::string message;
};

static WGPUInstance g_instance = nullptr;
static WGPUDevice g_device = nullptr;
static WGPUQueue g_queue = nullptr;

void onAdapterRequest(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                      const char* message, void* userdata) {
    auto* request = static_cast<AdapterRequest*>(userdata);
    request->adapter = status == WGPURequestAdapterStatus_Success ? adapter : nullptr;
    if (message) request->message = message;
    request->completed = true;
}

void onDeviceRequest(WGPURequestDeviceStatus status, WGPUDevice device,
                     const char* message, void* userdata) {
    auto* request = static_cast<DeviceRequest*>(userdata);
    request->device = status == WGPURequestDeviceStatus_Success ? device : nullptr;
    if (message) request->message = message;
    request->completed = true;
}

template<typename Request>
bool waitFor(Request& request) {
    // Browser WebGPU requests complete asynchronously. Asyncify yields to the
    // browser event loop instead of blocking the page's main thread.
    while (!request.completed) {
        emscripten_sleep(1);
    }
    return true;
}

} // namespace

std::unique_ptr<plume::RenderInterface> createBrowserInterface() {
    if (g_instance && g_device && g_queue) {
        return createInterface(g_instance, g_device, g_queue);
    }

    WGPUInstanceDescriptor instanceDesc{};
    g_instance = wgpuCreateInstance(&instanceDesc);
    if (!g_instance) return nullptr;

    WGPUSurface surface = nullptr;
    WGPUSurfaceDescriptorFromCanvasHTMLSelector canvasDesc{};
    canvasDesc.chain.next = nullptr;
    canvasDesc.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector;
    canvasDesc.selector = "#canvas";
    WGPUSurfaceDescriptor surfaceDesc{};
    surfaceDesc.nextInChain = &canvasDesc.chain;
    surface = wgpuInstanceCreateSurface(g_instance, &surfaceDesc);
    if (!surface) {
        wgpuInstanceRelease(g_instance);
        g_instance = nullptr;
        return nullptr;
    }

    WGPURequestAdapterOptions adapterOptions{};
    adapterOptions.compatibleSurface = surface;
    adapterOptions.powerPreference = WGPUPowerPreference_LowPower;

    AdapterRequest adapterRequest;
    wgpuInstanceRequestAdapter(g_instance, &adapterOptions,
                               onAdapterRequest, &adapterRequest);
    waitFor(adapterRequest);
    wgpuSurfaceRelease(surface);
    if (!adapterRequest.adapter) {
        wgpuInstanceRelease(g_instance);
        g_instance = nullptr;
        return nullptr;
    }

    DeviceRequest deviceRequest;
    wgpuAdapterRequestDevice(adapterRequest.adapter, nullptr,
                             onDeviceRequest, &deviceRequest);
    waitFor(deviceRequest);
    wgpuAdapterRelease(adapterRequest.adapter);

    if (!deviceRequest.device) {
        wgpuInstanceRelease(g_instance);
        g_instance = nullptr;
        return nullptr;
    }

    g_device = deviceRequest.device;
    g_queue = wgpuDeviceGetQueue(g_device);
    if (!g_queue) {
        wgpuDeviceRelease(g_device);
        wgpuInstanceRelease(g_instance);
        g_device = nullptr;
        g_instance = nullptr;
        return nullptr;
    }

    // These handles intentionally live for the lifetime of the browser app;
    // the plume interface borrows them and does not own the WebGPU device.
    return createInterface(g_instance, g_device, g_queue);
}

} // namespace plume_webgpu
