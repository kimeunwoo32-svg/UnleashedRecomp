#include "plume_bindings.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>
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

bool makeBindGroupLayoutEntry(const plume::RenderDescriptorRange& range,
                              WGPUBindGroupLayoutEntry& entry,
                              DescriptorSet::Slot* slot) {
    entry.binding = range.binding;
    entry.visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    switch (range.type) {
    case plume::RenderDescriptorRangeType::CONSTANT_BUFFER:
        entry.buffer.type = WGPUBufferBindingType_Uniform;
        entry.buffer.hasDynamicOffset = false;
        entry.buffer.minBindingSize = 0;
        if (slot) {
            slot->kind = DescriptorSet::Kind::Buffer;
            slot->bufferType = WGPUBufferBindingType_Uniform;
        }
        return true;
    case plume::RenderDescriptorRangeType::STRUCTURED_BUFFER:
    case plume::RenderDescriptorRangeType::BYTE_ADDRESS_BUFFER:
        entry.buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
        entry.buffer.hasDynamicOffset = false;
        entry.buffer.minBindingSize = 0;
        if (slot) {
            slot->kind = DescriptorSet::Kind::Buffer;
            slot->bufferType = WGPUBufferBindingType_ReadOnlyStorage;
        }
        return true;
    case plume::RenderDescriptorRangeType::READ_WRITE_STRUCTURED_BUFFER:
    case plume::RenderDescriptorRangeType::READ_WRITE_BYTE_ADDRESS_BUFFER:
        entry.buffer.type = WGPUBufferBindingType_Storage;
        entry.buffer.hasDynamicOffset = false;
        entry.buffer.minBindingSize = 0;
        if (slot) {
            slot->kind = DescriptorSet::Kind::Buffer;
            slot->bufferType = WGPUBufferBindingType_Storage;
        }
        return true;
    case plume::RenderDescriptorRangeType::TEXTURE:
        entry.texture.sampleType = WGPUTextureSampleType_Float;
        entry.texture.viewDimension = WGPUTextureViewDimension_2D;
        entry.texture.multisampled = false;
        if (slot) slot->kind = DescriptorSet::Kind::Texture;
        return true;
    case plume::RenderDescriptorRangeType::SAMPLER: {
        entry.sampler.type = WGPUSamplerBindingType_Filtering;
        if (range.immutableSampler) {
            const auto* immutable =
                dynamic_cast<const Sampler*>(range.immutableSampler[0]);
            if (!immutable || !immutable->handle()) return false;
            entry.sampler.type = immutable->isComparison()
                ? WGPUSamplerBindingType_Comparison
                : WGPUSamplerBindingType_Filtering;
        }
        if (slot) {
            slot->kind = DescriptorSet::Kind::Sampler;
            slot->samplerType = entry.sampler.type;
        }
        return true;
    }
    default:
        return false;
    }
}

bool isSupportedTextureForSampledBinding(const Texture* texture) {
    return texture && !texture->isDepth() && texture->arraySize() == 1;
}

} // namespace

Sampler::~Sampler() {
    if (sampler_) {
        wgpuSamplerRelease(sampler_);
        sampler_ = nullptr;
    }
}

std::unique_ptr<plume::RenderSampler> createSampler(
    WGPUDevice device, const plume::RenderSamplerDesc& desc) {
    if (!device || desc.mipLODBias != 0.0f || desc.minLOD < 0.0f ||
        desc.maxLOD < desc.minLOD ||
        desc.addressU == plume::RenderTextureAddressMode::BORDER ||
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

    WGPUSampler sampler = wgpuDeviceCreateSampler(device, &samplerDesc);
    if (!sampler) return nullptr;
    return std::make_unique<Sampler>(sampler, desc.comparisonEnabled);
}

DescriptorSet::DescriptorSet(WGPUDevice device, WGPUBindGroupLayout layout,
                             std::vector<Slot> slots)
    : device_(device), layout_(layout), slots_(std::move(slots)) {}

DescriptorSet::~DescriptorSet() {
    if (bindGroup_) {
        wgpuBindGroupRelease(bindGroup_);
        bindGroup_ = nullptr;
    }
    for (auto& slot : slots_) {
        if (!slot.assigned) continue;
        switch (slot.kind) {
        case Kind::Buffer:
            if (slot.entry.buffer) wgpuBufferRelease(slot.entry.buffer);
            break;
        case Kind::Texture:
            if (slot.entry.textureView) wgpuTextureViewRelease(slot.entry.textureView);
            break;
        case Kind::Sampler:
            if (slot.entry.sampler) wgpuSamplerRelease(slot.entry.sampler);
            break;
        }
        slot.assigned = false;
    }
    if (layout_) {
        wgpuBindGroupLayoutRelease(layout_);
        layout_ = nullptr;
    }
}

std::unique_ptr<DescriptorSet> DescriptorSet::create(
    WGPUDevice device, const plume::RenderDescriptorSetDesc& desc) {
    if (!device || (desc.descriptorRangesCount != 0 && !desc.descriptorRanges) ||
        desc.lastRangeIsBoundless || desc.boundlessRangeSize != 0) {
        return nullptr;
    }

    std::vector<WGPUBindGroupLayoutEntry> entries;
    std::vector<Slot> slots;
    std::unordered_set<uint32_t> bindings;
    uint32_t descriptorIndex = 0;
    entries.reserve(desc.descriptorRangesCount);
    slots.reserve(desc.descriptorRangesCount);

    for (uint32_t i = 0; i < desc.descriptorRangesCount; ++i) {
        const auto& range = desc.descriptorRanges[i];
        if (range.count != 1 || !bindings.insert(range.binding).second) {
            return nullptr;
        }

        WGPUBindGroupLayoutEntry entry{};
        Slot slot{};
        slot.descriptorIndex = descriptorIndex;
        slot.binding = range.binding;
        if (!makeBindGroupLayoutEntry(range, entry, &slot)) return nullptr;
        entries.push_back(entry);

        if (slot.kind == Kind::Sampler && range.immutableSampler) {
            const auto* sampler = dynamic_cast<const Sampler*>(range.immutableSampler[0]);
            if (!sampler || !sampler->handle()) return nullptr;
            wgpuSamplerReference(sampler->handle());
            slot.entry.sampler = sampler->handle();
            slot.assigned = true;
        }

        slots.push_back(slot);
        descriptorIndex += range.count;
    }

    WGPUBindGroupLayoutDescriptor layoutDesc{};
    layoutDesc.entryCount = entries.size();
    layoutDesc.entries = entries.empty() ? nullptr : entries.data();
    WGPUBindGroupLayout layout = wgpuDeviceCreateBindGroupLayout(device, &layoutDesc);
    if (!layout) {
        for (auto& slot : slots) {
            if (slot.assigned && slot.entry.sampler) {
                wgpuSamplerRelease(slot.entry.sampler);
                slot.assigned = false;
            }
        }
        return nullptr;
    }

    return std::unique_ptr<DescriptorSet>(
        new DescriptorSet(device, layout, std::move(slots)));
}

bool DescriptorSet::rebuildBindGroup() {
    if (!layout_ || !device_) return false;
    for (const auto& slot : slots_) {
        if (!slot.assigned) return false;
    }

    std::vector<WGPUBindGroupEntry> entries;
    entries.reserve(slots_.size());
    for (const auto& slot : slots_) entries.push_back(slot.entry);

    WGPUBindGroupDescriptor desc{};
    desc.layout = layout_;
    desc.entryCount = entries.size();
    desc.entries = entries.empty() ? nullptr : entries.data();

    WGPUBindGroup next = wgpuDeviceCreateBindGroup(device_, &desc);
    if (!next) return false;
    if (bindGroup_) wgpuBindGroupRelease(bindGroup_);
    bindGroup_ = next;
    return true;
}

void DescriptorSet::setBuffer(
    uint32_t descriptorIndex, const plume::RenderBuffer* resource,
    uint64_t bufferSize, const plume::RenderBufferStructuredView* structuredView,
    const plume::RenderBufferFormattedView* formattedView) {
    if (!resource || structuredView || formattedView) return;
    const auto* buffer = dynamic_cast<const Buffer*>(resource);
    if (!buffer || !buffer->handle()) return;

    auto found = std::find_if(slots_.begin(), slots_.end(),
        [descriptorIndex](const Slot& slot) {
            return slot.descriptorIndex == descriptorIndex &&
                   slot.kind == Kind::Buffer;
        });
    if (found == slots_.end()) return;

    const uint64_t size = bufferSize == 0 ? buffer->size() : bufferSize;
    if (size == 0 || size > buffer->size() || (size & 3u) != 0) return;
    if (found->bufferType == WGPUBufferBindingType_Uniform &&
        !buffer->supportsConstantUsage()) return;
    if ((found->bufferType == WGPUBufferBindingType_Storage ||
         found->bufferType == WGPUBufferBindingType_ReadOnlyStorage) &&
        !buffer->supportsStorageUsage()) return;

    if (found->assigned && found->entry.buffer) {
        wgpuBufferRelease(found->entry.buffer);
    }
    wgpuBufferReference(buffer->handle());
    found->entry = {};
    found->entry.binding = found->binding;
    found->entry.buffer = buffer->handle();
    found->entry.offset = 0;
    found->entry.size = size;
    found->assigned = true;
    rebuildBindGroup();
}

void DescriptorSet::setTexture(
    uint32_t descriptorIndex, const plume::RenderTexture* resource,
    plume::RenderTextureLayout, const plume::RenderTextureView* requestedView) {
    const auto* texture = dynamic_cast<const Texture*>(resource);
    if (!isSupportedTextureForSampledBinding(texture)) return;

    auto found = std::find_if(slots_.begin(), slots_.end(),
        [descriptorIndex](const Slot& slot) {
            return slot.descriptorIndex == descriptorIndex &&
                   slot.kind == Kind::Texture;
        });
    if (found == slots_.end()) return;

    WGPUTextureView view = nullptr;
    bool owned = false;
    if (requestedView) {
        const auto* viewWrapper = dynamic_cast<const TextureView*>(requestedView);
        if (!viewWrapper || !viewWrapper->handle()) return;
        view = viewWrapper->handle();
        wgpuTextureViewReference(view);
    } else {
        view = texture->createDefaultView();
        owned = view != nullptr;
    }
    if (!view) return;

    if (found->assigned && found->entry.textureView) {
        wgpuTextureViewRelease(found->entry.textureView);
    }
    found->entry = {};
    found->entry.binding = found->binding;
    found->entry.textureView = view;
    found->assigned = true;
    (void)owned;
    rebuildBindGroup();
}

void DescriptorSet::setSampler(
    uint32_t descriptorIndex, const plume::RenderSampler* resource) {
    const auto* sampler = dynamic_cast<const Sampler*>(resource);
    if (!sampler || !sampler->handle()) return;

    auto found = std::find_if(slots_.begin(), slots_.end(),
        [descriptorIndex](const Slot& slot) {
            return slot.descriptorIndex == descriptorIndex &&
                   slot.kind == Kind::Sampler;
        });
    if (found == slots_.end() ||
        sampler->isComparison() !=
            (found->samplerType == WGPUSamplerBindingType_Comparison)) return;

    if (found->assigned && found->entry.sampler) {
        wgpuSamplerRelease(found->entry.sampler);
    }
    wgpuSamplerReference(sampler->handle());
    found->entry = {};
    found->entry.binding = found->binding;
    found->entry.sampler = sampler->handle();
    found->assigned = true;
    rebuildBindGroup();
}

void DescriptorSet::setAccelerationStructure(
    uint32_t, const plume::RenderAccelerationStructure*) {
    // WebGPU does not expose raytracing acceleration structures.
}

PipelineLayout::PipelineLayout(
    WGPUPipelineLayout layout, std::vector<WGPUBindGroupLayout> bindGroupLayouts)
    : layout_(layout), bindGroupLayouts_(std::move(bindGroupLayouts)) {}

PipelineLayout::~PipelineLayout() {
    if (layout_) {
        wgpuPipelineLayoutRelease(layout_);
        layout_ = nullptr;
    }
    for (auto layout : bindGroupLayouts_) {
        if (layout) wgpuBindGroupLayoutRelease(layout);
    }
    bindGroupLayouts_.clear();
}

std::unique_ptr<PipelineLayout> PipelineLayout::create(
    WGPUDevice device, const plume::RenderPipelineLayoutDesc& desc) {
    if (!device || desc.pushConstantRangesCount != 0 ||
        desc.rootDescriptorDescsCount != 0 ||
        (desc.descriptorSetDescsCount != 0 && !desc.descriptorSetDescs) ||
        desc.descriptorSetDescsCount > 4) {
        return nullptr;
    }

    std::vector<WGPUBindGroupLayout> bindGroupLayouts;
    bindGroupLayouts.reserve(desc.descriptorSetDescsCount);

    for (uint32_t setIndex = 0; setIndex < desc.descriptorSetDescsCount; ++setIndex) {
        const auto& setDesc = desc.descriptorSetDescs[setIndex];
        if ((setDesc.descriptorRangesCount != 0 && !setDesc.descriptorRanges) ||
            setDesc.lastRangeIsBoundless || setDesc.boundlessRangeSize != 0) {
            for (auto layout : bindGroupLayouts) wgpuBindGroupLayoutRelease(layout);
            return nullptr;
        }

        std::vector<WGPUBindGroupLayoutEntry> entries;
        std::unordered_set<uint32_t> bindings;
        entries.reserve(setDesc.descriptorRangesCount);
        for (uint32_t i = 0; i < setDesc.descriptorRangesCount; ++i) {
            const auto& range = setDesc.descriptorRanges[i];
            if (range.count != 1 || !bindings.insert(range.binding).second) {
                for (auto layout : bindGroupLayouts) wgpuBindGroupLayoutRelease(layout);
                return nullptr;
            }
            WGPUBindGroupLayoutEntry entry{};
            if (!makeBindGroupLayoutEntry(range, entry, nullptr)) {
                for (auto layout : bindGroupLayouts) wgpuBindGroupLayoutRelease(layout);
                return nullptr;
            }
            entries.push_back(entry);
        }

        WGPUBindGroupLayoutDescriptor layoutDesc{};
        layoutDesc.entryCount = entries.size();
        layoutDesc.entries = entries.empty() ? nullptr : entries.data();
        WGPUBindGroupLayout layout =
            wgpuDeviceCreateBindGroupLayout(device, &layoutDesc);
        if (!layout) {
            for (auto existing : bindGroupLayouts) wgpuBindGroupLayoutRelease(existing);
            return nullptr;
        }
        bindGroupLayouts.push_back(layout);
    }

    WGPUPipelineLayoutDescriptor layoutDesc{};
    layoutDesc.bindGroupLayoutCount = bindGroupLayouts.size();
    layoutDesc.bindGroupLayouts =
        bindGroupLayouts.empty() ? nullptr : bindGroupLayouts.data();
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &layoutDesc);
    if (!layout) {
        for (auto existing : bindGroupLayouts) wgpuBindGroupLayoutRelease(existing);
        return nullptr;
    }
    return std::unique_ptr<PipelineLayout>(
        new PipelineLayout(layout, std::move(bindGroupLayouts)));
}

} // namespace plume_webgpu
