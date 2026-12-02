#pragma once

#include "plume_render_interface.h"
#include "plume_format_mapping.h"
#include "plume_texture.h"

#include <webgpu/webgpu.h>

#include <memory>
#include <string>

namespace plume_webgpu {

class SurfaceTexture final : public plume::RenderTexture {
public:
    SurfaceTexture(plume::RenderFormat format, uint32_t width, uint32_t height)
        : format_(format), width_(width), height_(height) {}
    ~SurfaceTexture() override;
    std::unique_ptr<plume::RenderTextureView>
        createTextureView(const plume::RenderTextureViewDesc& desc) const override;
    void setName(const std::string& name) override;
    WGPUTextureView createRenderAttachmentView() const;
    void setAcquiredTexture(WGPUTexture texture);
    void releaseAcquiredTexture();
    void setExtent(uint32_t width, uint32_t height) { width_ = width; height_ = height; }
    bool hasAcquiredTexture() const { return texture_ != nullptr; }
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
private:
    WGPUTexture texture_ = nullptr; // Owned surface acquisition.
    plume::RenderFormat format_ = plume::RenderFormat::UNKNOWN;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
};

class Framebuffer final : public plume::RenderFramebuffer {
public:
    Framebuffer(const plume::RenderTexture* colorTexture,
                const plume::RenderTexture* depthTexture,
                bool depthReadOnly, uint32_t width, uint32_t height);
    ~Framebuffer() override = default;
    uint32_t getWidth() const override { return width_; }
    uint32_t getHeight() const override { return height_; }
    WGPUTextureView createColorView() const;
    WGPUTextureView createDepthView() const;
    bool hasDepth() const { return depthTexture_ != nullptr; }
    bool depthReadOnly() const { return depthReadOnly_; }
    bool isValid() const { return colorTexture_ != nullptr; }
private:
    const plume::RenderTexture* colorTexture_ = nullptr; // Borrowed.
    const plume::RenderTexture* depthTexture_ = nullptr; // Borrowed.
    bool depthReadOnly_ = false;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
};

std::unique_ptr<plume::RenderFramebuffer> createFramebuffer(
    const plume::RenderFramebufferDesc& desc);

class SwapChain final : public plume::RenderSwapChain {
public:
    SwapChain(WGPUInstance instance, WGPUDevice device,
              plume::RenderWindow window, plume::RenderFormat format);
    ~SwapChain() override;

    bool isValid() const { return surface_ != nullptr; }
    bool present(uint32_t textureIndex, plume::RenderCommandSemaphore** waitSemaphores,
                 uint32_t waitSemaphoreCount) override;
    void wait() override;
    bool resize() override;
    bool needsResize() const override;
    void setVsyncEnabled(bool vsyncEnabled) override;
    bool isVsyncEnabled() const override;
    uint32_t getWidth() const override;
    uint32_t getHeight() const override;
    plume::RenderTexture* getTexture(uint32_t textureIndex) override;
    uint32_t getTextureCount() const override;
    bool acquireTexture(plume::RenderCommandSemaphore* signalSemaphore,
                        uint32_t* textureIndex) override;
    plume::RenderWindow getWindow() const override;
    bool isEmpty() const override;
    uint32_t getRefreshRate() const override;

private:
    bool configure(uint32_t width, uint32_t height);
    void releaseAcquired();

    WGPUInstance instance_ = nullptr; // Borrowed.
    WGPUDevice device_ = nullptr;    // Borrowed.
    WGPUSurface surface_ = nullptr;  // Owned.
    plume::RenderWindow window_{};
    WGPUTextureFormat format_ = WGPUTextureFormat_Undefined;
    plume::RenderFormat plumeFormat_ = plume::RenderFormat::UNKNOWN;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    bool vsyncEnabled_ = true;
    std::unique_ptr<SurfaceTexture> surfaceTexture_;
};

} // namespace plume_webgpu
