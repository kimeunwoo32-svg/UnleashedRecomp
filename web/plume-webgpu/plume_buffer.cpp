#include "plume_buffer.h"

#include <limits>

namespace plume_webgpu {
namespace {

bool hasFlag(plume::RenderBufferFlags flags, plume::RenderBufferFlags bit) {
    return (flags & bit) != 0;
}

} // namespace

bool toWebGPUBufferUsage(const plume::RenderBufferDesc& desc,
                         WGPUBufferUsageFlags& usage) {
    usage = 0;
    if (desc.size == 0 || (desc.size & 3u) != 0) {
        return false;
    }

    const auto flags = desc.flags;
    if (hasFlag(flags, plume::RenderBufferFlag::FORMATTED) ||
        hasFlag(flags, plume::RenderBufferFlag::ACCELERATION_STRUCTURE) ||
        hasFlag(flags, plume::RenderBufferFlag::ACCELERATION_STRUCTURE_INPUT) ||
        hasFlag(flags, plume::RenderBufferFlag::ACCELERATION_STRUCTURE_SCRATCH) ||
        hasFlag(flags, plume::RenderBufferFlag::SHADER_BINDING_TABLE)) {
        return false;
    }

    usage = WGPUBufferUsage_CopySrc | WGPUBufferUsage_CopyDst;

    if (hasFlag(flags, plume::RenderBufferFlag::VERTEX)) {
        usage |= WGPUBufferUsage_Vertex;
    }
    if (hasFlag(flags, plume::RenderBufferFlag::INDEX)) {
        usage |= WGPUBufferUsage_Index;
    }
    if (hasFlag(flags, plume::RenderBufferFlag::STORAGE) ||
        hasFlag(flags, plume::RenderBufferFlag::UNORDERED_ACCESS)) {
        usage |= WGPUBufferUsage_Storage;
    }
    if (hasFlag(flags, plume::RenderBufferFlag::CONSTANT)) {
        usage |= WGPUBufferUsage_Uniform;
    }

    switch (desc.heapType) {
    case plume::RenderHeapType::DEFAULT:
    case plume::RenderHeapType::UPLOAD:
        // UPLOAD uses a CPU staging vector and queueWriteBuffer; it does not
        // request MAP_WRITE because WebGPU restricts MAP_WRITE to COPY_SRC.
        return true;
    case plume::RenderHeapType::READBACK:
        // Mapping is asynchronous in WebGPU; plume's synchronous map()
        // contract cannot be represented safely by this initial backend.
        return false;
    case plume::RenderHeapType::GPU_UPLOAD:
    case plume::RenderHeapType::UNKNOWN:
    default:
        return false;
    }
}

std::unique_ptr<Buffer> Buffer::create(
    WGPUDevice device, WGPUQueue queue,
    const plume::RenderBufferDesc& desc) {
    if (!device || !queue ||
        desc.size > static_cast<uint64_t>(std::numeric_limits<size_t>::max())) {
        return nullptr;
    }

    WGPUBufferUsageFlags usage = 0;
    if (!toWebGPUBufferUsage(desc, usage)) {
        return nullptr;
    }

    WGPUBufferDescriptor bufferDesc{};
    bufferDesc.label = nullptr;
    bufferDesc.size = desc.size;
    bufferDesc.usage = usage;
    bufferDesc.mappedAtCreation = false;

    WGPUBuffer buffer = wgpuDeviceCreateBuffer(device, &bufferDesc);
    if (!buffer) {
        return nullptr;
    }

    try {
        return std::unique_ptr<Buffer>(
            new Buffer(device, queue, desc, buffer));
    } catch (...) {
        wgpuBufferDestroy(buffer);
        wgpuBufferRelease(buffer);
        return nullptr;
    }
}

Buffer::Buffer(WGPUDevice device, WGPUQueue queue,
               const plume::RenderBufferDesc& desc,
               WGPUBuffer buffer)
    : device_(device), queue_(queue), buffer_(buffer), desc_(desc) {
    if (desc_.heapType == plume::RenderHeapType::UPLOAD) {
        uploadStaging_.resize(static_cast<size_t>(desc_.size));
    }
}

Buffer::~Buffer() {
    if (buffer_) {
        wgpuBufferDestroy(buffer_);
        wgpuBufferRelease(buffer_);
        buffer_ = nullptr;
    }
}

void* Buffer::map(uint32_t subresource, const plume::RenderRange*) {
    if (subresource != 0 || !buffer_ || mapped_ ||
        desc_.heapType != plume::RenderHeapType::UPLOAD ||
        uploadStaging_.empty()) {
        return nullptr;
    }
    mapped_ = true;
    return uploadStaging_.data();
}

void Buffer::unmap(uint32_t subresource,
                   const plume::RenderRange* writtenRange) {
    if (subresource != 0 || !mapped_ || !buffer_ || !queue_) {
        return;
    }

    uint64_t begin = writtenRange ? writtenRange->begin : 0;
    uint64_t end = writtenRange ? writtenRange->end : desc_.size;
    if (begin <= end && end <= desc_.size && end > begin) {
        // queueWriteBuffer requires a four-byte aligned offset and byte count.
        // Expand the requested write span to legal boundaries; desc_.size is
        // already constrained to a multiple of four during creation.
        begin &= ~uint64_t(3);
        end = (end + 3u) & ~uint64_t(3);
        if (end <= desc_.size) {
            wgpuQueueWriteBuffer(queue_, buffer_, begin,
                                 uploadStaging_.data() + begin,
                                 static_cast<size_t>(end - begin));
        }
    }

    mapped_ = false;
}

std::unique_ptr<plume::RenderBufferFormattedView>
Buffer::createBufferFormattedView(plume::RenderFormat) {
    // WebGPU has no direct equivalent of Vulkan/D3D12 typed buffer views.
    return nullptr;
}

void Buffer::setName(const std::string& name) {
    if (buffer_) {
        wgpuBufferSetLabel(buffer_, name.c_str());
    }
}

uint64_t Buffer::getDeviceAddress() const {
    // WebGPU intentionally does not expose GPU virtual addresses.
    return 0;
}

} // namespace plume_webgpu
