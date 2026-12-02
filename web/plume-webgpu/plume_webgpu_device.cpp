#include "plume_webgpu_device.h"
#include "plume_command_queue.h"
#include "plume_swapchain.h"
#include "plume_pipeline.h"
#include "plume_shader.h"
#include "plume_texture.h"

#include <utility>

namespace plume_webgpu {
namespace {

bool mapFilter(plume::RenderFilter source, WGPUFilterMode& target) {
    switch (source) {
    case plume::RenderFilter::NEAREST: target = WGPUFilterMode_Nearest; return true;
    case plume::RenderFilter::LINEAR: target = WGPUFilterMode_Linear; return true;
    default: return false;
    }
}

bool mapMipmapMode(plume::RenderMipmapMode source, WGPUMipmapFilterMode& target) {
    switch (source) {
    case plume::RenderMipmapMode::NEAREST: target = WGPUMipmapFilterMode_Nearest; return true;
    case plume::RenderMipmapMode::LINEAR: target = WGPUMipmapFilterMode_Linear; return true;
    default: return false;
    }
}

bool mapAddressMode(plume::RenderTextureAddressMode source, WGPUAddressMode& target) {
    switch (source) {
    case plume::RenderTextureAddressMode::WRAP: target = WGPUAddressMode_Repeat; return true;
    case plume::RenderTextureAddressMode::MIRROR: target = WGPUAddressMode_MirrorRepeat; return true;
    case plume::RenderTextureAddressMode::CLAMP: target = WGPUAddressMode_ClampToEdge; return true;
    default: return false;
    }
}

bool mapComparison(plume::RenderComparisonFunction source, WGPUCompareFunction& target) {
    switch (source) {
    case plume::RenderComparisonFunction::NEVER: target = WGPUCompareFunction_Never; return true;
    case plume::RenderComparisonFunction::LESS: target = WGPUCompareFunction_Less; return true;
    case plume::RenderComparisonFunction::EQUAL: target = WGPUCompareFunction_Equal; return true;
    case plume::RenderComparisonFunction::LESS_EQUAL: target = WGPUCompareFunction_LessEqual; return true;
    case plume::RenderComparisonFunction::GREATER: target = WGPUCompareFunction_Greater; return true;
    case plume::RenderComparisonFunction::NOT_EQUAL: target = WGPUCompareFunction_NotEqual; return true;
    case plume::RenderComparisonFunction::GREATER_EQUAL: target = WGPUCompareFunction_GreaterEqual; return true;
    case plume::RenderComparisonFunction::ALWAYS: target = WGPUCompareFunction_Always; return true;
    default: return false;
    }
}

class Sampler final : public plume::RenderSampler {
public:
    explicit Sampler(WGPUSampler sampler) : sampler_(sampler) {}
    ~Sampler() override {
        if (sampler_) {
            wgpuSamplerRelease(sampler_);
            sampler_ = nullptr;
        }
    }
    WGPUSampler handle() const { return sampler_; }
private:
    WGPUSampler sampler_ = nullptr;
};

class LogicalFence final : public plume::RenderCommandFence {};
class LogicalSemaphore final : public plume::RenderCommandSemaphore {};

class QueryPool final : public plume::RenderQueryPool {
public:
    explicit QueryPool(uint32_t queryCount) : results_(queryCount, 0) {}
    void queryResults() override {}
    const uint64_t* getResults() const override { return results_.data(); }
    uint32_t getCount() const override {
        return static_cast<uint32_t>(results_.size());
    }
private:
    std::vector<uint64_t> results_;
};

class Pool final : public plume::RenderPool {
public:
    Pool(WGPUDevice device, WGPUQueue queue) : device_(device), queue_(queue) {}
    std::unique_ptr<plume::RenderBuffer> createBuffer(
        const plume::RenderBufferDesc& desc) override {
        return Buffer::create(device_, queue_, desc);
    }
    std::unique_ptr<plume::RenderTexture> createTexture(
        const plume::RenderTextureDesc& desc) override {
        return Texture::create(device_, desc);
    }
private:
    WGPUDevice device_ = nullptr; // Borrowed from the browser host.
    WGPUQueue queue_ = nullptr;   // Borrowed from the browser host.
};

} // namespace

Device::Device(WGPUInstance instance, WGPUDevice device, WGPUQueue queue)
    : instance_(instance), device_(device), queue_(queue) {
    description_.name = "WebGPU (browser)";
    // Keep capability flags conservative until each one is measured and
    // mapped to a concrete WebGPU feature/limit.
}

std::unique_ptr<plume::RenderDescriptorSet> Device::createDescriptorSet(const plume::RenderDescriptorSetDesc&) { return nullptr; }
std::unique_ptr<plume::RenderShader> Device::createShader(const void* data, uint64_t size, const char* entryPointName, plume::RenderShaderFormat format) {
    return plume_webgpu::createSPIRVShader(device_, data, size, entryPointName, format);
}
std::unique_ptr<plume::RenderSampler> Device::createSampler(const plume::RenderSamplerDesc& desc) {
    if (!device_ || desc.mipLODBias != 0.0f || desc.minLOD < 0.0f ||
        desc.maxLOD < desc.minLOD || desc.addressU == plume::RenderTextureAddressMode::BORDER ||
        desc.addressV == plume::RenderTextureAddressMode::BORDER ||
        desc.addressW == plume::RenderTextureAddressMode::BORDER ||
        desc.addressU == plume::RenderTextureAddressMode::MIRROR_ONCE ||
        desc.addressV == plume::RenderTextureAddressMode::MIRROR_ONCE ||
        desc.addressW == plume::RenderTextureAddressMode::MIRROR_ONCE) {
        return nullptr;
    }

    WGPUSamplerDescriptor samplerDesc{};
    if (!mapFilter(desc.minFilter, samplerDesc.minFilter) ||
        !mapFilter(desc.magFilter, samplerDesc.magFilter) ||
        !mapMipmapMode(desc.mipmapMode, samplerDesc.mipmapFilter) ||
        !mapAddressMode(desc.addressU, samplerDesc.addressModeU) ||
        !mapAddressMode(desc.addressV, samplerDesc.addressModeV) ||
        !mapAddressMode(desc.addressW, samplerDesc.addressModeW)) {
        return nullptr;
    }

    if (desc.anisotropyEnabled) {
        if (desc.maxAnisotropy < 2 || desc.maxAnisotropy > 16 ||
            desc.minFilter != plume::RenderFilter::LINEAR ||
            desc.magFilter != plume::RenderFilter::LINEAR ||
            desc.mipmapMode != plume::RenderMipmapMode::LINEAR) {
            return nullptr;
        }
        samplerDesc.maxAnisotropy = static_cast<uint16_t>(desc.maxAnisotropy);
    } else {
        samplerDesc.maxAnisotropy = 1;
    }

    samplerDesc.lodMinClamp = desc.minLOD;
    samplerDesc.lodMaxClamp = desc.maxLOD;
    samplerDesc.compare = WGPUCompareFunction_Undefined;
    if (desc.comparisonEnabled &&
        !mapComparison(desc.comparisonFunc, samplerDesc.compare)) {
        return nullptr;
    }

    WGPUSampler sampler = wgpuDeviceCreateSampler(device_, &samplerDesc);
    if (!sampler) return nullptr;
    return std::make_unique<Sampler>(sampler);
}
std::unique_ptr<plume::RenderPipeline> Device::createComputePipeline(const plume::RenderComputePipelineDesc&) { return nullptr; }
std::unique_ptr<plume::RenderPipeline> Device::createGraphicsPipeline(const plume::RenderGraphicsPipelineDesc& desc) {
    return plume_webgpu::createGraphicsPipeline(device_, desc);
}
std::unique_ptr<plume::RenderPipeline> Device::createRaytracingPipeline(const plume::RenderRaytracingPipelineDesc&, const plume::RenderPipeline*) { return nullptr; }
std::unique_ptr<plume::RenderCommandQueue> Device::createCommandQueue(plume::RenderCommandListType) {
    if (!instance_ || !device_ || !queue_) return nullptr;
    return std::make_unique<CommandQueue>(instance_, device_, queue_);
}

std::unique_ptr<plume::RenderBuffer> Device::createBuffer(const plume::RenderBufferDesc& desc) {
    return Buffer::create(device_, queue_, desc);
}

std::unique_ptr<plume::RenderTexture> Device::createTexture(const plume::RenderTextureDesc& desc) {
    return Texture::create(device_, desc);
}
std::unique_ptr<plume::RenderAccelerationStructure> Device::createAccelerationStructure(const plume::RenderAccelerationStructureDesc&) { return nullptr; }
std::unique_ptr<plume::RenderPool> Device::createPool(const plume::RenderPoolDesc&) {
    if (!device_ || !queue_) return nullptr;
    return std::make_unique<Pool>(device_, queue_);
}
std::unique_ptr<plume::RenderPipelineLayout> Device::createPipelineLayout(const plume::RenderPipelineLayoutDesc&) { return nullptr; }
std::unique_ptr<plume::RenderCommandFence> Device::createCommandFence() {
    return std::make_unique<LogicalFence>();
}
std::unique_ptr<plume::RenderCommandSemaphore> Device::createCommandSemaphore() {
    return std::make_unique<LogicalSemaphore>();
}
std::unique_ptr<plume::RenderFramebuffer> Device::createFramebuffer(const plume::RenderFramebufferDesc& desc) {
    return plume_webgpu::createFramebuffer(desc);
}
std::unique_ptr<plume::RenderQueryPool> Device::createQueryPool(uint32_t queryCount) {
    return std::make_unique<QueryPool>(queryCount);
}
void Device::setBottomLevelASBuildInfo(plume::RenderBottomLevelASBuildInfo&, const plume::RenderBottomLevelASMesh*, uint32_t, bool, bool) {}
void Device::setTopLevelASBuildInfo(plume::RenderTopLevelASBuildInfo&, const plume::RenderTopLevelASInstance*, uint32_t, bool, bool) {}
void Device::setShaderBindingTableInfo(plume::RenderShaderBindingTableInfo&, const plume::RenderShaderBindingGroups&, const plume::RenderPipeline*, plume::RenderDescriptorSet**, uint32_t) {}
const plume::RenderDeviceCapabilities& Device::getCapabilities() const { return capabilities_; }
const plume::RenderDeviceDescription& Device::getDescription() const { return description_; }
plume::RenderSampleCounts Device::getSampleCountsSupported(plume::RenderFormat) const {
    return plume::RenderSampleCount::COUNT_1;
}
bool Device::beginCapture() { return false; }
bool Device::endCapture() { return false; }

Interface::Interface(WGPUInstance instance, WGPUDevice device, WGPUQueue queue)
    : instance_(instance), device_(device), queue_(queue), deviceNames_{"WebGPU (browser)"} {
    capabilities_.shaderFormat = plume::RenderShaderFormat::UNKNOWN;
}

std::unique_ptr<plume::RenderDevice> Interface::createDevice(const std::string& preferredDeviceName) {
    if (!instance_ || !device_ || !queue_ ||
        (!preferredDeviceName.empty() && preferredDeviceName != deviceNames_.front())) {
        return nullptr;
    }
    return std::make_unique<Device>(instance_, device_, queue_);
}

const std::vector<std::string>& Interface::getDeviceNames() const {
    return deviceNames_;
}

const plume::RenderInterfaceCapabilities& Interface::getCapabilities() const {
    return capabilities_;
}

} // namespace plume_webgpu
