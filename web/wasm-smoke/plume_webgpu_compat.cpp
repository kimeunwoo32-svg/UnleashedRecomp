#include "plume_webgpu_compat.h"

namespace plume_webgpu {

std::optional<WGPUTextureFormat> toWebGPUFormat(Format format) {
    switch (format) {
    case Format::R8Unorm: return WGPUTextureFormat_R8Unorm;
    case Format::R8G8Unorm: return WGPUTextureFormat_RG8Unorm;
    case Format::R8G8B8A8Unorm: return WGPUTextureFormat_RGBA8Unorm;
    case Format::B8G8R8A8Unorm: return WGPUTextureFormat_BGRA8Unorm;
    case Format::R16Float: return WGPUTextureFormat_R16Float;
    case Format::R16G16Float: return WGPUTextureFormat_RG16Float;
    case Format::R16G16B16A16Float: return WGPUTextureFormat_RGBA16Float;
    case Format::R32Float: return WGPUTextureFormat_R32Float;
    case Format::R32G32Float: return WGPUTextureFormat_RG32Float;
    case Format::R32G32B32Float:
        // WebGPU has no 3-channel 32-bit float texture format.
        return std::nullopt;
    case Format::R32G32B32A32Float: return WGPUTextureFormat_RGBA32Float;
    case Format::D16Unorm:
        // WebGPU has no D16Unorm depth format.
        return std::nullopt;
    case Format::D32Float: return WGPUTextureFormat_Depth32Float;
    case Format::Unknown: return std::nullopt;
    }
    return std::nullopt;
}

std::optional<WGPUBufferUsageFlags> toWebGPUBufferUsage(uint32_t uses) {
    constexpr uint32_t known = BufferUseVertex | BufferUseIndex |
        BufferUseUniform | BufferUseStorage | BufferUseCopySource |
        BufferUseCopyDestination | BufferUseMapRead | BufferUseMapWrite;
    if ((uses & ~known) != 0 || uses == BufferUseNone) {
        return std::nullopt;
    }

    const bool mapRead = (uses & BufferUseMapRead) != 0;
    const bool mapWrite = (uses & BufferUseMapWrite) != 0;
    const uint32_t nonCopy = uses & ~(BufferUseCopySource | BufferUseCopyDestination);
    // WebGPU restricts mapped buffers to COPY_SRC (MAP_READ) or COPY_DST
    // (MAP_WRITE), respectively. Mixing mapping with vertex/storage/etc. is
    // not a valid direct usage combination.
    if ((mapRead && (mapWrite || nonCopy != 0 || (uses & BufferUseCopyDestination) != 0)) ||
        (mapWrite && (nonCopy != 0 || (uses & BufferUseCopySource) != 0))) {
        return std::nullopt;
    }

    WGPUBufferUsageFlags result = WGPUBufferUsage_None;
    if (uses & BufferUseVertex) result |= WGPUBufferUsage_Vertex;
    if (uses & BufferUseIndex) result |= WGPUBufferUsage_Index;
    if (uses & BufferUseUniform) result |= WGPUBufferUsage_Uniform;
    if (uses & BufferUseStorage) result |= WGPUBufferUsage_Storage;
    if (uses & BufferUseCopySource) result |= WGPUBufferUsage_CopySrc;
    if (uses & BufferUseCopyDestination) result |= WGPUBufferUsage_CopyDst;
    if (mapRead) result |= WGPUBufferUsage_MapRead;
    if (mapWrite) result |= WGPUBufferUsage_MapWrite;
    return result;
}

const CapabilityPolicy& getCapabilityPolicy() {
    static const CapabilityPolicy policy{};
    return policy;
}

const char* runCompatibilitySelfTest() {
    const auto color = toWebGPUFormat(Format::R8G8B8A8Unorm);
    const auto depth = toWebGPUFormat(Format::D32Float);
    const auto unsupportedThreeChannel = toWebGPUFormat(Format::R32G32B32Float);
    const auto vertexAndCopy = toWebGPUBufferUsage(BufferUseVertex | BufferUseCopyDestination);
    const auto invalidMapMix = toWebGPUBufferUsage(BufferUseMapRead | BufferUseVertex);

    if (!color || *color != WGPUTextureFormat_RGBA8Unorm ||
        !depth || *depth != WGPUTextureFormat_Depth32Float ||
        unsupportedThreeChannel.has_value() || !vertexAndCopy ||
        invalidMapMix.has_value()) {
        return "Plume/WebGPU compatibility policy: FAIL.";
    }

    const auto& capabilities = getCapabilityPolicy();
    if (!capabilities.graphics || capabilities.rayTracing ||
        capabilities.deviceAddress || capabilities.descriptorIndexing ||
        capabilities.binarySemaphores) {
        return "Plume/WebGPU capability policy: FAIL.";
    }
    return "Plume/WebGPU compatibility policy: PASS (format, buffer-usage, and unsupported-feature checks).";
}

} // namespace plume_webgpu
