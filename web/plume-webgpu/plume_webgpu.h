#pragma once

#include "plume_webgpu_device.h"

#include <memory>

namespace plume_webgpu {

// The browser host owns the WGPUInstance/WGPUDevice/WGPUQueue. Keep all three alive for as long
// as the returned plume interface, device, pools, and buffers are in use.
std::unique_ptr<plume::RenderInterface> createInterface(
    WGPUInstance instance, WGPUDevice device, WGPUQueue queue);

#if defined(__EMSCRIPTEN__)
// Requests the browser adapter/device asynchronously and resumes through Asyncify.
std::unique_ptr<plume::RenderInterface> createBrowserInterface();
#endif

} // namespace plume_webgpu
