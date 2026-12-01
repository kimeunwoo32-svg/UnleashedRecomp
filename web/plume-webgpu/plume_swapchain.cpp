#include "plume_swapchain.h"

#include <emscripten/html5.h>

#include <utility>
#include <emscripten/html5_webgpu.h>

namespace plume_webgpu {
namespace {

class SurfaceTextureView final : public plume::RenderTextureView {
public:
    explicit SurfaceTextureView(WGPUTextureView view) : view_(view) {}
    ~SurfaceTextureView() override {
        if (view_) wgpuTextureViewRelease(view_);
    }
private:
    WGPUTextureView view_ = nullptr;
};

} // namespace

SurfaceTexture::~SurfaceTexture() {
    releaseAcquiredTexture();
}

void SurfaceTexture::setAcquiredTexture(WGPUTexture texture) {
    if (texture_ && texture_ != texture) {
        wgpuTextureRelease(texture_);
    }
    texture_ = texture;
}

void SurfaceTexture::releaseAcquiredTexture() {
    if (texture_) {
        wgpuTextureRelease(texture_);
        texture_ = nullptr;
    }
}

std::unique_ptr<plume::RenderTextureView>
SurfaceTexture::createTextureView(const plume::RenderTextureViewDesc& desc) const {
    // The current surface texture is a single-mip 2D render attachment.
    // Non-default view reinterpretation is deliberately rejected.
    if (!texture_ ||
        (desc.dimension != plume::RenderTextureViewDimension::UNKNOWN &&
         desc.dimension != plume::RenderTextureViewDimension::TEXTURE_2D) ||
        (desc.format != plume::RenderFormat::UNKNOWN && desc.format != format_) ||
        (desc.mipLevels != UINT32_MAX && desc.mipLevels != 1) || desc.mipSlice != 0 ||
        (desc.arraySize != UINT32_MAX && desc.arraySize != 1) || desc.arrayIndex != 0 ||
        desc.componentMapping.r != plume::RenderSwizzle::IDENTITY ||
        desc.componentMapping.g != plume::RenderSwizzle::IDENTITY ||
        desc.componentMapping.b != plume::RenderSwizzle::IDENTITY ||
        desc.componentMapping.a != plume::RenderSwizzle::IDENTITY) {
        return nullptr;
    }
    WGPUTextureView view = wgpuTextureCreateView(texture_, nullptr);
    if (!view) return nullptr;
    return std::make_unique<SurfaceTextureView>(view);
}

void SurfaceTexture::setName(const std::string&) {
    // Surface textures are owned by the browser surface and are transient.
}

WGPUTextureView SurfaceTexture::createRenderAttachmentView() const {
    return texture_ ? wgpuTextureCreateView(texture_, nullptr) : nullptr;
}

Framebuffer::Framebuffer(const SurfaceTexture& texture) : texture_(&texture) {}

WGPUTextureView Framebuffer::createColorView() const {
    return texture_ ? texture_->createRenderAttachmentView() : nullptr;
}

std::unique_ptr<plume::RenderFramebuffer> createFramebuffer(
    const plume::RenderFramebufferDesc& desc) {
    if (!desc.colorAttachments || desc.colorAttachmentsCount != 1 ||
        desc.colorAttachmentViews || desc.depthAttachment ||
        desc.depthAttachmentView || desc.depthAttachmentReadOnly) {
        return nullptr;
    }
    const auto* surfaceTexture =
        dynamic_cast<const SurfaceTexture*>(desc.colorAttachments[0]);
    if (!surfaceTexture || surfaceTexture->width() == 0 ||
        surfaceTexture->height() == 0) {
        return nullptr;
    }
    return std::make_unique<Framebuffer>(*surfaceTexture);
}

SwapChain::SwapChain(WGPUInstance instance, WGPUDevice device,
                     plume::RenderWindow window, plume::RenderFormat format)
    : instance_(instance), device_(device), window_(std::move(window)), plumeFormat_(format) {
    if (!instance_ || !device_ ||
        !toWebGPUTextureFormat(format, format_) ||
        (format_ != WGPUTextureFormat_BGRA8Unorm &&
         format_ != WGPUTextureFormat_RGBA8Unorm) ||
        window_.canvasSelector.empty()) {
        return;
    }

    WGPUSurfaceDescriptorFromCanvasHTMLSelector canvasDesc{};
    canvasDesc.chain.next = nullptr;
    canvasDesc.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector;
    canvasDesc.selector = window_.canvasSelector.c_str();

    WGPUSurfaceDescriptor surfaceDesc{};
    surfaceDesc.nextInChain = &canvasDesc.chain;
    surface_ = wgpuInstanceCreateSurface(instance_, &surfaceDesc);
    if (!surface_) return;

    int canvasWidth = 0;
    int canvasHeight = 0;
    if ((window_.width == 0 || window_.height == 0) &&
        emscripten_get_canvas_element_size(window_.canvasSelector.c_str(),
                                           &canvasWidth, &canvasHeight) == EMSCRIPTEN_RESULT_SUCCESS) {
        if (window_.width == 0) window_.width = static_cast<uint32_t>(canvasWidth);
        if (window_.height == 0) window_.height = static_cast<uint32_t>(canvasHeight);
    }

    if (!configure(window_.width, window_.height)) {
        wgpuSurfaceRelease(surface_);
        surface_ = nullptr;
        return;
    }
    surfaceTexture_ = std::make_unique<SurfaceTexture>(
        plumeFormat_, width_, height_);
}

SwapChain::~SwapChain() {
    releaseAcquired();
    if (surface_) {
        wgpuSurfaceUnconfigure(surface_);
        wgpuSurfaceRelease(surface_);
        surface_ = nullptr;
    }
}

bool SwapChain::configure(uint32_t width, uint32_t height) {
    if (!surface_ || !device_ || width == 0 || height == 0) return false;
    releaseAcquired();

    WGPUSurfaceConfiguration config{};
    config.device = device_;
    config.format = format_;
    config.usage = WGPUTextureUsage_RenderAttachment;
    config.alphaMode = WGPUCompositeAlphaMode_Auto;
    config.width = width;
    config.height = height;
    config.presentMode = WGPUPresentMode_Fifo;
    wgpuSurfaceConfigure(surface_, &config);

    width_ = width;
    height_ = height;
    if (surfaceTexture_) surfaceTexture_->setExtent(width, height);
    window_.width = width;
    window_.height = height;
    return true;
}

bool SwapChain::present(uint32_t textureIndex,
                        plume::RenderCommandSemaphore**,
                        uint32_t waitSemaphoreCount) {
    // Queue submissions and presentation share the browser's single WGPUQueue;
    // its FIFO ordering replaces native wait-semaphore chaining here.
    (void)waitSemaphoreCount;
    if (textureIndex != 0 || !surface_ ||
        !surfaceTexture_ || !surfaceTexture_->hasAcquiredTexture()) {
        return false;
    }
    wgpuSurfacePresent(surface_);
    releaseAcquired();
    return true;
}

void SwapChain::wait() {
    // WebGPU presentation and queue completion are asynchronous. No synchronous
    // wait primitive is exposed by this initial browser swapchain.
}

bool SwapChain::resize() {
    int width = 0;
    int height = 0;
    if (emscripten_get_canvas_element_size(window_.canvasSelector.c_str(),
                                           &width, &height) != EMSCRIPTEN_RESULT_SUCCESS ||
        width <= 0 || height <= 0) {
        return false;
    }
    return configure(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
}

bool SwapChain::needsResize() const {
    int width = 0;
    int height = 0;
    return emscripten_get_canvas_element_size(window_.canvasSelector.c_str(),
                                               &width, &height) == EMSCRIPTEN_RESULT_SUCCESS &&
        width > 0 && height > 0 &&
        (static_cast<uint32_t>(width) != width_ ||
         static_cast<uint32_t>(height) != height_);
}

void SwapChain::setVsyncEnabled(bool vsyncEnabled) {
    // Browser surfaces use FIFO presentation; disabling vsync is not exposed.
    vsyncEnabled_ = true;
    (void)vsyncEnabled;
}

bool SwapChain::isVsyncEnabled() const { return vsyncEnabled_; }
uint32_t SwapChain::getWidth() const { return width_; }
uint32_t SwapChain::getHeight() const { return height_; }

plume::RenderTexture* SwapChain::getTexture(uint32_t textureIndex) {
    return textureIndex == 0 ? surfaceTexture_.get() : nullptr;
}

uint32_t SwapChain::getTextureCount() const { return 1; }

bool SwapChain::acquireTexture(plume::RenderCommandSemaphore* signalSemaphore,
                               uint32_t* textureIndex) {
    // Surface acquisition is synchronous; the adapter's logical semaphore
    // is only a plume-side ordering token.
    (void)signalSemaphore;
    if (!surface_ || !surfaceTexture_ ||
        surfaceTexture_->hasAcquiredTexture() || !textureIndex) return false;

    WGPUSurfaceTexture current{};
    wgpuSurfaceGetCurrentTexture(surface_, &current);
    if (current.status != WGPUSurfaceGetCurrentTextureStatus_Success ||
        !current.texture) {
        return false;
    }

    surfaceTexture_->setAcquiredTexture(current.texture);
    *textureIndex = 0;
    return true;
}

plume::RenderWindow SwapChain::getWindow() const { return window_; }
bool SwapChain::isEmpty() const { return surface_ == nullptr; }
uint32_t SwapChain::getRefreshRate() const { return 0; }

void SwapChain::releaseAcquired() {
    if (surfaceTexture_) surfaceTexture_->releaseAcquiredTexture();
}

} // namespace plume_webgpu
