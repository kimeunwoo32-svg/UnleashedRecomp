#include "plume_webgpu.h"

namespace plume_webgpu {

std::unique_ptr<plume::RenderInterface> createInterface(
    WGPUInstance instance, WGPUDevice device, WGPUQueue queue) {
    if (!instance || !device || !queue) {
        return nullptr;
    }
    return std::make_unique<Interface>(instance, device, queue);
}

} // namespace plume_webgpu
