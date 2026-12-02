#pragma once

#include "plume_render_interface.h"
#include "plume_buffer.h"
#include "plume_pipeline.h"
#include "plume_swapchain.h"
#include "plume_texture.h"
#include "plume_bindings.h"

#include <webgpu/webgpu.h>

#include <memory>
#include <vector>

namespace plume_webgpu {

class CommandList final : public plume::RenderCommandList {
public:
    explicit CommandList(WGPUDevice device);
    ~CommandList() override;

    void begin() override;
    void end() override;
    void barriers(plume::RenderBarrierStages, const plume::RenderBufferBarrier*, uint32_t,
                  const plume::RenderTextureBarrier*, uint32_t) override;
    void dispatch(uint32_t, uint32_t, uint32_t) override;
    void traceRays(uint32_t, uint32_t, uint32_t, plume::RenderBufferReference,
                   const plume::RenderShaderBindingGroupsInfo&) override;
    void drawInstanced(uint32_t, uint32_t, uint32_t, uint32_t) override;
    void drawIndexedInstanced(uint32_t, uint32_t, uint32_t, int32_t, uint32_t) override;
    void setPipeline(const plume::RenderPipeline*) override;
    void setComputePipelineLayout(const plume::RenderPipelineLayout*) override;
    void setComputePushConstants(uint32_t, const void*, uint32_t, uint32_t) override;
    void setComputeDescriptorSet(plume::RenderDescriptorSet*, uint32_t) override;
    void setGraphicsPipelineLayout(const plume::RenderPipelineLayout*) override;
    void setGraphicsPushConstants(uint32_t, const void*, uint32_t, uint32_t) override;
    void setGraphicsDescriptorSet(plume::RenderDescriptorSet*, uint32_t) override;
    void setGraphicsRootDescriptor(plume::RenderBufferReference, uint32_t) override;
    void setRaytracingPipelineLayout(const plume::RenderPipelineLayout*) override;
    void setRaytracingPushConstants(uint32_t, const void*, uint32_t, uint32_t) override;
    void setRaytracingDescriptorSet(plume::RenderDescriptorSet*, uint32_t) override;
    void setIndexBuffer(const plume::RenderIndexBufferView*) override;
    void setVertexBuffers(uint32_t, const plume::RenderVertexBufferView*, uint32_t,
                          const plume::RenderInputSlot*) override;
    void setViewports(const plume::RenderViewport*, uint32_t) override;
    void setScissors(const plume::RenderRect*, uint32_t) override;
    void setFramebuffer(const plume::RenderFramebuffer*) override;
    void setDepthBias(float, float, float) override;
    void clearColor(uint32_t, plume::RenderColor, const plume::RenderRect*, uint32_t) override;
    void clearDepthStencil(bool, bool, float, uint32_t, const plume::RenderRect*, uint32_t) override;
    void copyBufferRegion(plume::RenderBufferReference, plume::RenderBufferReference, uint64_t) override;
    void copyTextureRegion(const plume::RenderTextureCopyLocation&,
                           const plume::RenderTextureCopyLocation&, uint32_t, uint32_t,
                           uint32_t, const plume::RenderBox*) override;
    void copyBuffer(const plume::RenderBuffer*, const plume::RenderBuffer*) override;
    void copyTexture(const plume::RenderTexture*, const plume::RenderTexture*) override;
    void resolveTexture(const plume::RenderTexture*, const plume::RenderTexture*) override;
    void resolveTextureRegion(const plume::RenderTexture*, uint32_t, uint32_t,
                              const plume::RenderTexture*, const plume::RenderRect*,
                              plume::RenderResolveMode) override;
    void buildBottomLevelAS(const plume::RenderAccelerationStructure*,
                            plume::RenderBufferReference,
                            const plume::RenderBottomLevelASBuildInfo&) override;
    void buildTopLevelAS(const plume::RenderAccelerationStructure*,
                         plume::RenderBufferReference, plume::RenderBufferReference,
                         const plume::RenderTopLevelASBuildInfo&) override;
    void discardTexture(const plume::RenderTexture*) override;
    void resetQueryPool(const plume::RenderQueryPool*, uint32_t, uint32_t) override;
    void writeTimestamp(const plume::RenderQueryPool*, uint32_t) override;

    bool ready() const;
    WGPUCommandBuffer consume();

private:
    void rejectUnsupported();
    bool beginRenderPass(bool clear, const plume::RenderColor& color = plume::RenderColor());
    void endRenderPass();
    void applyRenderState();

    struct BoundVertexBuffer {
        uint32_t slot = 0;
        WGPUBuffer buffer = nullptr;
        uint64_t offset = 0;
        uint64_t size = 0;
    };

    WGPUDevice device_ = nullptr; // Borrowed.
    WGPUCommandEncoder encoder_ = nullptr; // Owned while recording.
    WGPUCommandBuffer commandBuffer_ = nullptr; // Owned until submitted.
    WGPURenderPassEncoder renderPass_ = nullptr; // Owned while the pass is active.
    WGPUTextureView activeColorView_ = nullptr; // Owned for the active pass.
    WGPUTextureView activeDepthView_ = nullptr; // Owned for the active pass.
    bool pendingDepthClear_ = false;
    float pendingDepthClearValue_ = 1.0f;
    const Framebuffer* framebuffer_ = nullptr; // Borrowed for this command recording.
    const GraphicsPipeline* pipeline_ = nullptr; // Borrowed.
    std::vector<BoundVertexBuffer> vertexBuffers_;
    const PipelineLayout* graphicsLayout_ = nullptr; // Borrowed.
    std::vector<WGPUBindGroup> graphicsBindGroups_; // Borrowed from descriptor sets.
    WGPUBuffer indexBuffer_ = nullptr; // Borrowed through Buffer.
    uint64_t indexOffset_ = 0;
    uint64_t indexSize_ = 0;
    WGPUIndexFormat indexFormat_ = WGPUIndexFormat_Undefined;
    bool hasIndexBuffer_ = false;
    plume::RenderViewport viewport_{};
    bool hasViewport_ = false;
    plume::RenderRect scissor_{};
    bool hasScissor_ = false;
    bool recording_ = false;
    bool invalid_ = false;
};

class CommandQueue final : public plume::RenderCommandQueue {
public:
    CommandQueue(WGPUInstance instance, WGPUDevice device, WGPUQueue queue) : instance_(instance), device_(device), queue_(queue) {}

    std::unique_ptr<plume::RenderCommandList> createCommandList() override;
    std::unique_ptr<plume::RenderSwapChain> createSwapChain(
        plume::RenderWindow, uint32_t, plume::RenderFormat, uint32_t) override;
    void executeCommandLists(const plume::RenderCommandList**, uint32_t,
                             plume::RenderCommandSemaphore**, uint32_t,
                             plume::RenderCommandSemaphore**, uint32_t,
                             plume::RenderCommandFence*) override;
    void waitForCommandFence(plume::RenderCommandFence*) override;

private:
    WGPUInstance instance_ = nullptr; // Borrowed.
    WGPUDevice device_ = nullptr;     // Borrowed.
    WGPUQueue queue_ = nullptr;       // Borrowed.
};

} // namespace plume_webgpu
