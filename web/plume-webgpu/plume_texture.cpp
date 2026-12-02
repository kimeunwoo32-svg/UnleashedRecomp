#include "plume_texture.h"

#include <limits>

namespace plume_webgpu {
namespace {

bool identityMapping(const plume::RenderComponentMapping& mapping) {
    return mapping.r == plume::RenderSwizzle::IDENTITY &&
           mapping.g == plume::RenderSwizzle::IDENTITY &&
           mapping.b == plume::RenderSwizzle::IDENTITY &&
           mapping.a == plume::RenderSwizzle::IDENTITY;
}

} // namespace

TextureView::~TextureView() {
    if (view_) {
        wgpuTextureViewRelease(view_);
        view_ = nullptr;
    }
}

Texture::Texture(WGPUTexture texture, plume::RenderTextureDesc desc,
                 WGPUTextureFormat format, bool depth)
    : texture_(texture), desc_(desc), format_(format), depth_(depth) {}

Texture::~Texture() {
    if (texture_) {
        wgpuTextureDestroy(texture_);
        wgpuTextureRelease(texture_);
        texture_ = nullptr;
    }
}

std::unique_ptr<Texture> Texture::create(
    WGPUDevice device, const plume::RenderTextureDesc& desc) {
    if (!device || desc.dimension != plume::RenderTextureDimension::TEXTURE_2D ||
        desc.width == 0 || desc.height == 0 || desc.depth != 1 ||
        desc.mipLevels == 0 || desc.arraySize == 0 ||
        desc.multisampling.sampleCount != plume::RenderSampleCount::COUNT_1 ||
        desc.multisampling.sampleLocationsEnabled ||
        desc.textureArrangement != plume::RenderTextureArrangement::UNKNOWN ||
        (desc.flags & (plume::RenderTextureFlag::STORAGE |
                       plume::RenderTextureFlag::UNORDERED_ACCESS)) != 0) {
        return nullptr;
    }

    WGPUTextureFormat format = WGPUTextureFormat_Undefined;
    if (!toWebGPUTextureFormat(desc.format, format)) return nullptr;
    const bool depth = format == WGPUTextureFormat_Depth32Float;
    if (depth && (desc.flags & plume::RenderTextureFlag::RENDER_TARGET) != 0) {
        return nullptr;
    }
    if (!depth && (desc.flags & plume::RenderTextureFlag::DEPTH_TARGET) != 0) {
        return nullptr;
    }

    const bool cube = (desc.flags & plume::RenderTextureFlag::CUBE) != 0;
    if ((cube && desc.arraySize != 6) || (!cube && desc.arraySize != 1)) {
        return nullptr;
    }

    WGPUTextureUsageFlags usage = WGPUTextureUsage_TextureBinding;
    if (!depth) {
        usage |= WGPUTextureUsage_CopySrc | WGPUTextureUsage_CopyDst;
    }
    if ((desc.flags & (plume::RenderTextureFlag::RENDER_TARGET |
                       plume::RenderTextureFlag::DEPTH_TARGET)) != 0) {
        usage |= WGPUTextureUsage_RenderAttachment;
    }

    WGPUTextureDescriptor textureDesc{};
    textureDesc.usage = usage;
    textureDesc.dimension = WGPUTextureDimension_2D;
    textureDesc.size.width = desc.width;
    textureDesc.size.height = desc.height;
    textureDesc.size.depthOrArrayLayers = desc.arraySize;
    textureDesc.format = format;
    textureDesc.mipLevelCount = desc.mipLevels;
    textureDesc.sampleCount = 1;

    WGPUTexture texture = wgpuDeviceCreateTexture(device, &textureDesc);
    if (!texture) return nullptr;
    return std::unique_ptr<Texture>(
        new Texture(texture, desc, format, depth));
}

std::unique_ptr<plume::RenderTextureView>
Texture::createTextureView(const plume::RenderTextureViewDesc& desc) const {
    if (!texture_ || !identityMapping(desc.componentMapping) ||
        (desc.format != plume::RenderFormat::UNKNOWN &&
         desc.format != desc_.format)) {
        return nullptr;
    }

    WGPUTextureViewDimension dimension = WGPUTextureViewDimension_2D;
    uint32_t baseLayer = desc.arrayIndex;
    uint32_t layerCount = desc.arraySize == UINT32_MAX
        ? desc_.arraySize : desc.arraySize;
    switch (desc.dimension) {
    case plume::RenderTextureViewDimension::UNKNOWN:
    case plume::RenderTextureViewDimension::TEXTURE_2D:
        if (desc_.arraySize != 1) return nullptr;
        break;
    case plume::RenderTextureViewDimension::TEXTURE_CUBE:
        if ((desc_.flags & plume::RenderTextureFlag::CUBE) == 0 ||
            desc_.arraySize != 6 || baseLayer != 0 || layerCount != 6) {
            return nullptr;
        }
        dimension = WGPUTextureViewDimension_Cube;
        break;
    default:
        return nullptr;
    }

    const uint32_t mipCount = desc.mipLevels == UINT32_MAX
        ? desc_.mipLevels : desc.mipLevels;
    if (mipCount == 0 || desc.mipSlice >= desc_.mipLevels ||
        mipCount > desc_.mipLevels - desc.mipSlice ||
        layerCount == 0 || baseLayer >= desc_.arraySize ||
        layerCount > desc_.arraySize - baseLayer) {
        return nullptr;
    }

    WGPUTextureViewDescriptor viewDesc{};
    viewDesc.format = format_;
    viewDesc.dimension = dimension;
    viewDesc.baseMipLevel = desc.mipSlice;
    viewDesc.mipLevelCount = mipCount;
    viewDesc.baseArrayLayer = baseLayer;
    viewDesc.arrayLayerCount = layerCount;
    viewDesc.aspect = WGPUTextureAspect_All;

    WGPUTextureView view = wgpuTextureCreateView(texture_, &viewDesc);
    if (!view) return nullptr;
    return std::make_unique<TextureView>(view);
}

WGPUTextureView Texture::createDefaultView() const {
    return texture_ ? wgpuTextureCreateView(texture_, nullptr) : nullptr;
}

void Texture::setName(const std::string& name) {
    if (texture_) wgpuTextureSetLabel(texture_, name.c_str());
}

} // namespace plume_webgpu
