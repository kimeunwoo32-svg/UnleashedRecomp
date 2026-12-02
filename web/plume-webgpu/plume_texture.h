#pragma once

#include "plume_render_interface.h"
#include "plume_format_mapping.h"

#include <webgpu/webgpu.h>

#include <memory>
#include <string>

namespace plume_webgpu {

class TextureView final : public plume::RenderTextureView {
public:
    explicit TextureView(WGPUTextureView view) : view_(view) {}
    ~TextureView() override;
    WGPUTextureView handle() const { return view_; }
private:
    WGPUTextureView view_ = nullptr;
};

class Texture final : public plume::RenderTexture {
public:
    static std::unique_ptr<Texture> create(
        WGPUDevice device, const plume::RenderTextureDesc& desc);
    ~Texture() override;

    std::unique_ptr<plume::RenderTextureView>
        createTextureView(const plume::RenderTextureViewDesc& desc) const override;
    void setName(const std::string& name) override;

    WGPUTexture handle() const { return texture_; }
    WGPUTextureView createDefaultView() const;
    uint32_t width() const { return desc_.width; }
    uint32_t height() const { return desc_.height; }
    uint32_t mipLevels() const { return desc_.mipLevels; }
    uint32_t arraySize() const { return desc_.arraySize; }
    plume::RenderFormat format() const { return desc_.format; }
    bool isDepth() const { return depth_; }
    bool isRenderTarget() const {
        return (desc_.flags & plume::RenderTextureFlag::RENDER_TARGET) != 0;
    }
    bool isDepthTarget() const {
        return depth_ && (desc_.flags & plume::RenderTextureFlag::DEPTH_TARGET) != 0;
    }

private:
    Texture(WGPUTexture texture, plume::RenderTextureDesc desc,
            WGPUTextureFormat format, bool depth);

    WGPUTexture texture_ = nullptr;
    plume::RenderTextureDesc desc_{};
    WGPUTextureFormat format_ = WGPUTextureFormat_Undefined;
    bool depth_ = false;
};

} // namespace plume_webgpu
