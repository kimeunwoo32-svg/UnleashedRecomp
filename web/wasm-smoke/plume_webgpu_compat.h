#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace plume_webgpu {

// This deliberately small vocabulary mirrors the subset of plume formats and
// buffer intents that can be represented directly by WebGPU. It is kept
// independent of plume headers until the Emscripten RenderWindow boundary is
// resolved in the pinned plume submodule.
enum class Format {
    Unknown,
    R8Unorm,
    R8G8Unorm,
    R8G8B8A8Unorm,
    B8G8R8A8Unorm,
    R16Float,
    R16G16Float,
    R16G16B16A16Float,
    R32Float,
    R32G32Float,
    R32G32B32Float,
    R32G32B32A32Float,
    D16Unorm,
    D32Float,
};

enum BufferUse : uint32_t {
    BufferUseNone = 0,
    BufferUseVertex = 1u << 0,
    BufferUseIndex = 1u << 1,
    BufferUseUniform = 1u << 2,
    BufferUseStorage = 1u << 3,
    BufferUseCopySource = 1u << 4,
    BufferUseCopyDestination = 1u << 5,
    BufferUseMapRead = 1u << 6,
    BufferUseMapWrite = 1u << 7,
};

std::optional<WGPUTextureFormat> toWebGPUFormat(Format format);
std::optional<WGPUBufferUsageFlags> toWebGPUBufferUsage(uint32_t uses);

struct CapabilityPolicy {
    bool graphics = true;
    bool compute = true;
    bool rayTracing = false;
    bool deviceAddress = false;
    bool descriptorIndexing = false;
    bool binarySemaphores = false;
    bool timestampQueries = false; // Requires an optional browser feature.
};

const CapabilityPolicy& getCapabilityPolicy();
const char* runCompatibilitySelfTest();

} // namespace plume_webgpu
