#include "plume_webgpu.h"

namespace plume_webgpu {

std::unique_ptr<plume::RenderInterface> createInterface(
    WGPUDevice device, WGPUQueue queue) {
    if (!device || !queue) {
        return nullptr;
    }
    return std::make_unique<Interface>(device, queue);
}

} // namespace plume_webgpu
