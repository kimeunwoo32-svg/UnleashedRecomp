#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>

namespace plume_webgpu {

// Small browser-surface owner used as the first swap-chain lifecycle slice.
// It intentionally does not claim to implement plume::RenderSwapChain yet.
class CanvasSurface {
public:
    CanvasSurface() = default;
    ~CanvasSurface();

    CanvasSurface(const CanvasSurface&) = delete;
    CanvasSurface& operator=(const CanvasSurface&) = delete;

    bool initialize(WGPUDevice device, WGPUInstance instance,
                    const char* canvasSelector, uint32_t width,
                    uint32_t height, WGPUTextureFormat format);
    bool resize(uint32_t width, uint32_t height);
    bool acquire(WGPUTextureView* outView);
    bool present();
    void discardAcquired();

    bool isInitialized() const { return surface_ != nullptr; }
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }

private:
    void releaseAcquired();

    WGPUDevice device_ = nullptr;       // Borrowed from the Emscripten host.
    WGPUInstance instance_ = nullptr;  // Owned by this object.
    WGPUSurface surface_ = nullptr;    // Owned by this object.
    WGPUTexture acquiredTexture_ = nullptr;
    WGPUTextureView acquiredView_ = nullptr;
    WGPUTextureFormat format_ = WGPUTextureFormat_Undefined;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
};

} // namespace plume_webgpu
