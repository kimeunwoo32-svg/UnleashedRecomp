#pragma once

#include "plume_webgpu_device.h"

#include <memory>

namespace plume_webgpu {

// The browser host owns the WGPUDevice/WGPUQueue. Keep both alive for as long
// as the returned plume interface, device, pools, and buffers are in use.
std::unique_ptr<plume::RenderInterface> createInterface(
    WGPUDevice device, WGPUQueue queue);

} // namespace plume_webgpu
