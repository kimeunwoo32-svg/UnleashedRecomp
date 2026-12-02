#pragma once

#include "plume_render_interface.h"
#include <webgpu/webgpu.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace plume_webgpu {

// Conservative first implementation of plume's buffer interface.
// Device and queue handles are borrowed; the buffer handle is owned.
class Buffer final : public plume::RenderBuffer {
public:
    static std::unique_ptr<Buffer> create(
        WGPUDevice device, WGPUQueue queue,
        const plume::RenderBufferDesc& desc);

    ~Buffer() override;

    void* map(uint32_t subresource = 0,
              const plume::RenderRange* readRange = nullptr) override;
    void unmap(uint32_t subresource = 0,
               const plume::RenderRange* writtenRange = nullptr) override;
    std::unique_ptr<plume::RenderBufferFormattedView>
        createBufferFormattedView(plume::RenderFormat format) override;
    void setName(const std::string& name) override;
    uint64_t getDeviceAddress() const override;

    WGPUBuffer handle() const { return buffer_; }
    uint64_t size() const { return desc_.size; }
    bool supportsVertexUsage() const { return (desc_.flags & plume::RenderBufferFlag::VERTEX) != 0; }
    bool supportsIndexUsage() const { return (desc_.flags & plume::RenderBufferFlag::INDEX) != 0; }
    bool supportsConstantUsage() const { return (desc_.flags & plume::RenderBufferFlag::CONSTANT) != 0; }
    bool supportsStorageUsage() const {
        return (desc_.flags & (plume::RenderBufferFlag::STORAGE |
                               plume::RenderBufferFlag::UNORDERED_ACCESS)) != 0;
    }
    bool supportsCopySource() const { return buffer_ != nullptr; }
    bool supportsCopyDestination() const { return buffer_ != nullptr; }

private:
    Buffer(WGPUDevice device, WGPUQueue queue,
           const plume::RenderBufferDesc& desc,
           WGPUBuffer buffer);

    WGPUDevice device_ = nullptr; // Borrowed.
    WGPUQueue queue_ = nullptr;   // Borrowed.
    WGPUBuffer buffer_ = nullptr; // Owned.
    plume::RenderBufferDesc desc_;
    std::vector<uint8_t> uploadStaging_;
    bool mapped_ = false;
};

// Converts the pinned plume buffer descriptor into WebGPU usage flags.
// Unsupported heap/flag combinations return false.
bool toWebGPUBufferUsage(const plume::RenderBufferDesc& desc,
                         WGPUBufferUsageFlags& usage);

} // namespace plume_webgpu
