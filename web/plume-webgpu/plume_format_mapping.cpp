#include "plume_format_mapping.h"

namespace plume_webgpu {

bool toWebGPUTextureFormat(plume::RenderFormat source,
                           WGPUTextureFormat& destination) {
    switch (source) {
    case plume::RenderFormat::R32G32B32A32_FLOAT:
        destination = WGPUTextureFormat_RGBA32Float;
        return true;
    case plume::RenderFormat::R16G16B16A16_FLOAT:
        destination = WGPUTextureFormat_RGBA16Float;
        return true;
    case plume::RenderFormat::R16G16B16A16_UNORM:
        destination = WGPUTextureFormat_RGBA16Unorm;
        return true;
    case plume::RenderFormat::R32G32_FLOAT:
        destination = WGPUTextureFormat_RG32Float;
        return true;
    case plume::RenderFormat::R8G8B8A8_UNORM:
        destination = WGPUTextureFormat_RGBA8Unorm;
        return true;
    case plume::RenderFormat::B8G8R8A8_UNORM:
        destination = WGPUTextureFormat_BGRA8Unorm;
        return true;
    case plume::RenderFormat::R16G16_FLOAT:
        destination = WGPUTextureFormat_RG16Float;
        return true;
    case plume::RenderFormat::D32_FLOAT:
        destination = WGPUTextureFormat_Depth32Float;
        return true;
    case plume::RenderFormat::R32_FLOAT:
        destination = WGPUTextureFormat_R32Float;
        return true;
    case plume::RenderFormat::R8G8_UNORM:
        destination = WGPUTextureFormat_RG8Unorm;
        return true;
    case plume::RenderFormat::R16_FLOAT:
        destination = WGPUTextureFormat_R16Float;
        return true;
    case plume::RenderFormat::R8_UNORM:
        destination = WGPUTextureFormat_R8Unorm;
        return true;
    default:
        destination = WGPUTextureFormat_Undefined;
        return false;
    }
}

bool fromWebGPUTextureFormat(WGPUTextureFormat source,
                             plume::RenderFormat& destination) {
    switch (source) {
    case WGPUTextureFormat_RGBA32Float:
        destination = plume::RenderFormat::R32G32B32A32_FLOAT;
        return true;
    case WGPUTextureFormat_RGBA16Float:
        destination = plume::RenderFormat::R16G16B16A16_FLOAT;
        return true;
    case WGPUTextureFormat_RGBA16Unorm:
        destination = plume::RenderFormat::R16G16B16A16_UNORM;
        return true;
    case WGPUTextureFormat_RG32Float:
        destination = plume::RenderFormat::R32G32_FLOAT;
        return true;
    case WGPUTextureFormat_RGBA8Unorm:
        destination = plume::RenderFormat::R8G8B8A8_UNORM;
        return true;
    case WGPUTextureFormat_BGRA8Unorm:
        destination = plume::RenderFormat::B8G8R8A8_UNORM;
        return true;
    case WGPUTextureFormat_RG16Float:
        destination = plume::RenderFormat::R16G16_FLOAT;
        return true;
    case WGPUTextureFormat_Depth32Float:
        destination = plume::RenderFormat::D32_FLOAT;
        return true;
    case WGPUTextureFormat_R32Float:
        destination = plume::RenderFormat::R32_FLOAT;
        return true;
    case WGPUTextureFormat_RG8Unorm:
        destination = plume::RenderFormat::R8G8_UNORM;
        return true;
    case WGPUTextureFormat_R16Float:
        destination = plume::RenderFormat::R16_FLOAT;
        return true;
    case WGPUTextureFormat_R8Unorm:
        destination = plume::RenderFormat::R8_UNORM;
        return true;
    default:
        destination = plume::RenderFormat::UNKNOWN;
        return false;
    }
}

} // namespace plume_webgpu
