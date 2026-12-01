#pragma once

#include "plume_render_interface.h"
#include "plume_buffer.h"

#include <webgpu/webgpu.h>

#include <memory>
#include <string>
#include <vector>

namespace plume_webgpu {

// Browser device adapter. Buffers, buffer-copy command submission, and a
// canvas surface swapchain are implemented; unsupported rendering operations
// fail closed instead of silently issuing incomplete GPU work.
class Device final : public plume::RenderDevice {
public:
    Device(WGPUInstance instance, WGPUDevice device, WGPUQueue queue);

    std::unique_ptr<plume::RenderDescriptorSet> createDescriptorSet(const plume::RenderDescriptorSetDesc&) override;
    std::unique_ptr<plume::RenderShader> createShader(const void*, uint64_t, const char*, plume::RenderShaderFormat) override;
    std::unique_ptr<plume::RenderSampler> createSampler(const plume::RenderSamplerDesc&) override;
    std::unique_ptr<plume::RenderPipeline> createComputePipeline(const plume::RenderComputePipelineDesc&) override;
    std::unique_ptr<plume::RenderPipeline> createGraphicsPipeline(const plume::RenderGraphicsPipelineDesc&) override;
    std::unique_ptr<plume::RenderPipeline> createRaytracingPipeline(const plume::RenderRaytracingPipelineDesc&, const plume::RenderPipeline*) override;
    std::unique_ptr<plume::RenderCommandQueue> createCommandQueue(plume::RenderCommandListType) override;
    std::unique_ptr<plume::RenderBuffer> createBuffer(const plume::RenderBufferDesc&) override;
    std::unique_ptr<plume::RenderTexture> createTexture(const plume::RenderTextureDesc&) override;
    std::unique_ptr<plume::RenderAccelerationStructure> createAccelerationStructure(const plume::RenderAccelerationStructureDesc&) override;
    std::unique_ptr<plume::RenderPool> createPool(const plume::RenderPoolDesc&) override;
    std::unique_ptr<plume::RenderPipelineLayout> createPipelineLayout(const plume::RenderPipelineLayoutDesc&) override;
    std::unique_ptr<plume::RenderCommandFence> createCommandFence() override;
    std::unique_ptr<plume::RenderCommandSemaphore> createCommandSemaphore() override;
    std::unique_ptr<plume::RenderFramebuffer> createFramebuffer(const plume::RenderFramebufferDesc&) override;
    std::unique_ptr<plume::RenderQueryPool> createQueryPool(uint32_t) override;
    void setBottomLevelASBuildInfo(plume::RenderBottomLevelASBuildInfo&, const plume::RenderBottomLevelASMesh*, uint32_t, bool, bool) override;
    void setTopLevelASBuildInfo(plume::RenderTopLevelASBuildInfo&, const plume::RenderTopLevelASInstance*, uint32_t, bool, bool) override;
    void setShaderBindingTableInfo(plume::RenderShaderBindingTableInfo&, const plume::RenderShaderBindingGroups&, const plume::RenderPipeline*, plume::RenderDescriptorSet**, uint32_t) override;
    const plume::RenderDeviceCapabilities& getCapabilities() const override;
    const plume::RenderDeviceDescription& getDescription() const override;
    plume::RenderSampleCounts getSampleCountsSupported(plume::RenderFormat) const override;
    bool beginCapture() override;
    bool endCapture() override;

    WGPUDevice handle() const { return device_; }

private:
    WGPUInstance instance_ = nullptr; // Borrowed from the browser host.
    WGPUDevice device_ = nullptr;     // Borrowed from the browser host.
    WGPUQueue queue_ = nullptr;   // Borrowed from the browser host.
    plume::RenderDeviceCapabilities capabilities_{};
    plume::RenderDeviceDescription description_{};
};

class Interface final : public plume::RenderInterface {
public:
    Interface(WGPUInstance instance, WGPUDevice device, WGPUQueue queue);
    std::unique_ptr<plume::RenderDevice> createDevice(const std::string& preferredDeviceName = "") override;
    const std::vector<std::string>& getDeviceNames() const override;
    const plume::RenderInterfaceCapabilities& getCapabilities() const override;

private:
    WGPUInstance instance_ = nullptr; // Borrowed.
    WGPUDevice device_ = nullptr;     // Borrowed.
    WGPUQueue queue_ = nullptr;  // Borrowed.
    std::vector<std::string> deviceNames_;
    plume::RenderInterfaceCapabilities capabilities_{};
};

} // namespace plume_webgpu
