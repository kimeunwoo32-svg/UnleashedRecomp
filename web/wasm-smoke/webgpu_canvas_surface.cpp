#include "webgpu_canvas_surface.h"

#include <emscripten/html5_webgpu.h>

namespace plume_webgpu {

CanvasSurface::~CanvasSurface() {
    releaseAcquired();
    if (surface_) {
        wgpuSurfaceUnconfigure(surface_);
        wgpuSurfaceRelease(surface_);
        surface_ = nullptr;
    }
    if (instance_) {
        wgpuInstanceRelease(instance_);
        instance_ = nullptr;
    }
}

bool CanvasSurface::initialize(WGPUDevice device, WGPUInstance instance,
                               const char* canvasSelector, uint32_t width,
                               uint32_t height, WGPUTextureFormat format) {
    if (surface_ || !device || !instance || !canvasSelector ||
        canvasSelector[0] == '\0' || width == 0 || height == 0 ||
        format == WGPUTextureFormat_Undefined) {
        return false;
    }

    WGPUSurfaceDescriptorFromCanvasHTMLSelector canvasDesc{};
    canvasDesc.chain.next = nullptr;
    canvasDesc.chain.sType = WGPUSType_SurfaceDescriptorFromCanvasHTMLSelector;
    canvasDesc.selector = canvasSelector;

    WGPUSurfaceDescriptor surfaceDesc{};
    surfaceDesc.nextInChain = &canvasDesc.chain;
    WGPUSurface surface = wgpuInstanceCreateSurface(instance, &surfaceDesc);
    if (!surface) {
        return false;
    }

    device_ = device;
    instance_ = instance;
    surface_ = surface;
    format_ = format;
    if (!resize(width, height)) {
        wgpuSurfaceRelease(surface_);
        wgpuInstanceRelease(instance_);
        surface_ = nullptr;
        instance_ = nullptr;
        device_ = nullptr;
        return false;
    }
    return true;
}

bool CanvasSurface::resize(uint32_t width, uint32_t height) {
    if (!surface_ || !device_ || width == 0 || height == 0) {
        return false;
    }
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
    return true;
}

bool CanvasSurface::acquire(WGPUTextureView* outView) {
    if (!outView || !surface_ || acquiredTexture_ || width_ == 0 || height_ == 0) {
        return false;
    }
    *outView = nullptr;

    WGPUSurfaceTexture current{};
    wgpuSurfaceGetCurrentTexture(surface_, &current);
    if (current.status != WGPUSurfaceGetCurrentTextureStatus_Success ||
        !current.texture) {
        return false;
    }

    WGPUTextureView view = wgpuTextureCreateView(current.texture, nullptr);
    if (!view) {
        wgpuTextureRelease(current.texture);
        return false;
    }
    acquiredTexture_ = current.texture;
    acquiredView_ = view;
    *outView = view; // Borrowed until present() or discardAcquired().
    return true;
}

bool CanvasSurface::present() {
    if (!surface_ || !acquiredTexture_ || !acquiredView_) {
        return false;
    }
    wgpuSurfacePresent(surface_);
    releaseAcquired();
    return true;
}

void CanvasSurface::discardAcquired() {
    releaseAcquired();
}

void CanvasSurface::releaseAcquired() {
    if (acquiredView_) {
        wgpuTextureViewRelease(acquiredView_);
        acquiredView_ = nullptr;
    }
    if (acquiredTexture_) {
        wgpuTextureRelease(acquiredTexture_);
        acquiredTexture_ = nullptr;
    }
}

} // namespace plume_webgpu
