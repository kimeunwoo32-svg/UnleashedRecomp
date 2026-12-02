#pragma once

#include "plume_render_interface.h"
#include "plume_buffer.h"
#include "plume_texture.h"

#include <webgpu/webgpu.h>

#include <memory>
#include <vector>

namespace plume_webgpu {

class Sampler final : public plume::RenderSampler {
public:
    explicit Sampler(WGPUSampler sampler, bool comparison = false)
        : sampler_(sampler), comparison_(comparison) {}
    ~Sampler() override;
    WGPUSampler handle() const { return sampler_; }
    bool isComparison() const { return comparison_; }
private:
    WGPUSampler sampler_ = nullptr;
    bool comparison_ = false;
};

std::unique_ptr<plume::RenderSampler> createSampler(
    WGPUDevice device, const plume::RenderSamplerDesc& desc);

class DescriptorSet final : public plume::RenderDescriptorSet {
public:
    static std::unique_ptr<DescriptorSet> create(
        WGPUDevice device, const plume::RenderDescriptorSetDesc& desc);
    ~DescriptorSet() override;

    void setBuffer(uint32_t descriptorIndex, const plume::RenderBuffer* buffer,
                   uint64_t bufferSize = 0,
                   const plume::RenderBufferStructuredView* bufferStructuredView = nullptr,
                   const plume::RenderBufferFormattedView* bufferFormattedView = nullptr) override;
    void setTexture(uint32_t descriptorIndex, const plume::RenderTexture* texture,
                    plume::RenderTextureLayout textureLayout,
                    const plume::RenderTextureView* textureView = nullptr) override;
    void setSampler(uint32_t descriptorIndex, const plume::RenderSampler* sampler) override;
    void setAccelerationStructure(uint32_t descriptorIndex,
                                  const plume::RenderAccelerationStructure* accelerationStructure) override;

    WGPUBindGroup handle() const { return bindGroup_; }

public:
    enum class Kind { Buffer, Texture, Sampler };
    struct Slot {
        uint32_t descriptorIndex = 0;
        uint32_t binding = 0;
        Kind kind = Kind::Buffer;
        WGPUBufferBindingType bufferType = WGPUBufferBindingType_Undefined;
        WGPUSamplerBindingType samplerType = WGPUSamplerBindingType_Undefined;
        WGPUBindGroupEntry entry{};
        bool assigned = false;
    };

private:
    DescriptorSet(WGPUDevice device, WGPUBindGroupLayout layout,
                  std::vector<Slot> slots);
    bool rebuildBindGroup();

    WGPUDevice device_ = nullptr; // Borrowed.
    WGPUBindGroupLayout layout_ = nullptr; // Owned.
    WGPUBindGroup bindGroup_ = nullptr; // Owned.
    std::vector<Slot> slots_;
};

class PipelineLayout final : public plume::RenderPipelineLayout {
public:
    static std::unique_ptr<PipelineLayout> create(
        WGPUDevice device, const plume::RenderPipelineLayoutDesc& desc);
    ~PipelineLayout() override;

    WGPUPipelineLayout handle() const { return layout_; }
    uint32_t bindGroupCount() const {
        return static_cast<uint32_t>(bindGroupLayouts_.size());
    }

private:
    PipelineLayout(WGPUPipelineLayout layout,
                   std::vector<WGPUBindGroupLayout> bindGroupLayouts);

    WGPUPipelineLayout layout_ = nullptr; // Owned.
    std::vector<WGPUBindGroupLayout> bindGroupLayouts_;
};

} // namespace plume_webgpu
