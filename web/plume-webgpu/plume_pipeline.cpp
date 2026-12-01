#include "plume_pipeline.h"
#include "plume_shader.h"
#include "plume_format_mapping.h"

#include <vector>

namespace plume_webgpu {
namespace {

bool mapVertexFormat(plume::RenderFormat format, WGPUVertexFormat& result) {
    switch (format) {
    case plume::RenderFormat::R32G32_FLOAT:
        result = WGPUVertexFormat_Float32x2; return true;
    case plume::RenderFormat::R32G32B32_FLOAT:
        result = WGPUVertexFormat_Float32x3; return true;
    case plume::RenderFormat::R32G32B32A32_FLOAT:
        result = WGPUVertexFormat_Float32x4; return true;
    case plume::RenderFormat::R8G8B8A8_UNORM:
        result = WGPUVertexFormat_Unorm8x4; return true;
    default:
        return false;
    }
}

bool mapTopology(plume::RenderPrimitiveTopology source, WGPUPrimitiveTopology& result) {
    switch (source) {
    case plume::RenderPrimitiveTopology::POINT_LIST: result = WGPUPrimitiveTopology_PointList; return true;
    case plume::RenderPrimitiveTopology::LINE_LIST: result = WGPUPrimitiveTopology_LineList; return true;
    case plume::RenderPrimitiveTopology::LINE_STRIP: result = WGPUPrimitiveTopology_LineStrip; return true;
    case plume::RenderPrimitiveTopology::TRIANGLE_LIST: result = WGPUPrimitiveTopology_TriangleList; return true;
    case plume::RenderPrimitiveTopology::TRIANGLE_STRIP: result = WGPUPrimitiveTopology_TriangleStrip; return true;
    default: return false;
    }
}

} // namespace

GraphicsPipeline::GraphicsPipeline(WGPURenderPipeline pipeline) : pipeline_(pipeline) {}

GraphicsPipeline::~GraphicsPipeline() {
    if (pipeline_) {
        wgpuRenderPipelineRelease(pipeline_);
        pipeline_ = nullptr;
    }
}

void GraphicsPipeline::setName(const std::string& name) {
    (void)name; // No portable label setter in the pinned Emscripten C API.
}

plume::RenderPipelineProgram GraphicsPipeline::getProgram(const std::string& name) const {
    (void)name;
    return plume::RenderPipelineProgram{};
}

std::unique_ptr<plume::RenderPipeline> createGraphicsPipeline(
    WGPUDevice device, const plume::RenderGraphicsPipelineDesc& desc) {
    if (!device || !desc.vertexShader || !desc.pixelShader ||
        desc.geometryShader || desc.pipelineLayout ||
        desc.renderTargetCount != 1 || !desc.inputSlots || desc.inputSlotsCount == 0 ||
        !desc.inputElements || desc.inputElementsCount == 0 ||
        desc.depthEnabled || desc.stencilEnabled || desc.depthTargetFormat != plume::RenderFormat::UNKNOWN ||
        desc.logicOpEnabled || desc.alphaToCoverageEnabled ||
        desc.multisampling.sampleCount != plume::RenderSampleCount::COUNT_1) {
        return nullptr;
    }

    const auto* vertexShader = dynamic_cast<const Shader*>(desc.vertexShader);
    const auto* pixelShader = dynamic_cast<const Shader*>(desc.pixelShader);
    if (!vertexShader || !pixelShader || !vertexShader->handle() || !pixelShader->handle()) {
        return nullptr;
    }

    WGPUTextureFormat targetFormat = WGPUTextureFormat_Undefined;
    if (!toWebGPUTextureFormat(desc.renderTargetFormat[0], targetFormat) ||
        targetFormat == WGPUTextureFormat_Depth32Float) {
        return nullptr;
    }

    WGPUPrimitiveTopology topology{};
    if (!mapTopology(desc.primitiveTopology, topology)) return nullptr;

    WGPUCullMode cullMode = WGPUCullMode_None;
    switch (desc.cullMode) {
    case plume::RenderCullMode::NONE: cullMode = WGPUCullMode_None; break;
    case plume::RenderCullMode::FRONT: cullMode = WGPUCullMode_Front; break;
    case plume::RenderCullMode::BACK: cullMode = WGPUCullMode_Back; break;
    default: return nullptr;
    }

    std::vector<WGPUVertexAttribute> attributes;
    attributes.reserve(desc.inputElementsCount);
    for (uint32_t i = 0; i < desc.inputElementsCount; ++i) {
        const auto& input = desc.inputElements[i];
        WGPUVertexFormat format{};
        if (!mapVertexFormat(input.format, format)) return nullptr;
        WGPUVertexAttribute attribute{};
        attribute.format = format;
        attribute.offset = input.alignedByteOffset;
        attribute.shaderLocation = input.location;
        attributes.push_back(attribute);
    }

    std::vector<WGPUVertexBufferLayout> buffers;
    buffers.reserve(desc.inputSlotsCount);
    for (uint32_t i = 0; i < desc.inputSlotsCount; ++i) {
        const auto& slot = desc.inputSlots[i];
        if (slot.classification != plume::RenderInputSlotClassification::PER_VERTEX_DATA ||
            slot.stride == 0) return nullptr;
        WGPUVertexBufferLayout layout{};
        layout.arrayStride = slot.stride;
        layout.stepMode = WGPUVertexStepMode_Vertex;
        for (const auto& input : desc.inputElements) {
            if (input.slotIndex == slot.index) {
                // The attribute list is compacted by slot below.
                break;
            }
        }
        buffers.push_back(layout);
    }

    // WebGPU requires each slot's attributes to be contiguous in its layout.
    std::vector<std::vector<WGPUVertexAttribute>> slotAttributes(desc.inputSlotsCount);
    for (uint32_t i = 0; i < desc.inputElementsCount; ++i) {
        const auto& input = desc.inputElements[i];
        bool found = false;
        for (uint32_t slot = 0; slot < desc.inputSlotsCount; ++slot) {
            if (desc.inputSlots[slot].index == input.slotIndex) {
                WGPUVertexFormat format{};
                if (!mapVertexFormat(input.format, format)) return nullptr;
                WGPUVertexAttribute attribute{};
                attribute.format = format;
                attribute.offset = input.alignedByteOffset;
                attribute.shaderLocation = input.location;
                slotAttributes[slot].push_back(attribute);
                found = true;
                break;
            }
        }
        if (!found) return nullptr;
    }
    for (uint32_t slot = 0; slot < desc.inputSlotsCount; ++slot) {
        if (slotAttributes[slot].empty()) return nullptr;
        buffers[slot].attributeCount = static_cast<uint32_t>(slotAttributes[slot].size());
        buffers[slot].attributes = slotAttributes[slot].data();
    }

    WGPUVertexState vertexState{};
    vertexState.module = vertexShader->handle();
    vertexState.entryPoint = "vs_main";
    vertexState.bufferCount = static_cast<uint32_t>(buffers.size());
    vertexState.buffers = buffers.data();

    WGPUColorTargetState colorTarget{};
    colorTarget.format = targetFormat;
    colorTarget.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fragmentState{};
    fragmentState.module = pixelShader->handle();
    fragmentState.entryPoint = "fs_main";
    fragmentState.targetCount = 1;
    fragmentState.targets = &colorTarget;

    WGPURenderPipelineDescriptor pipelineDesc{};
    pipelineDesc.vertex = vertexState;
    pipelineDesc.fragment = &fragmentState;
    pipelineDesc.primitive.topology = topology;
    pipelineDesc.primitive.cullMode = cullMode;
    pipelineDesc.primitive.frontFace = WGPUFrontFace_CCW;
    pipelineDesc.multisample.count = 1;
    pipelineDesc.multisample.mask = 0xFFFFFFFFu;

    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(device, &pipelineDesc);
    if (!pipeline) return nullptr;
    return std::make_unique<GraphicsPipeline>(pipeline);
}

} // namespace plume_webgpu
