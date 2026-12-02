#include "plume_pipeline.h"
#include "plume_shader.h"
#include "plume_format_mapping.h"
#include "plume_bindings.h"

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
    case plume::RenderFormat::R32_FLOAT:
        result = WGPUVertexFormat_Float32; return true;
    case plume::RenderFormat::R32_UINT:
        result = WGPUVertexFormat_Uint32; return true;
    case plume::RenderFormat::R32_SINT:
        result = WGPUVertexFormat_Sint32; return true;
    case plume::RenderFormat::R8G8B8A8_UNORM:
        result = WGPUVertexFormat_Unorm8x4; return true;
    case plume::RenderFormat::R8G8B8A8_UINT:
        result = WGPUVertexFormat_Uint8x4; return true;
    case plume::RenderFormat::R8G8B8A8_SNORM:
        result = WGPUVertexFormat_Snorm8x4; return true;
    case plume::RenderFormat::R8G8B8A8_SINT:
        result = WGPUVertexFormat_Sint8x4; return true;
    case plume::RenderFormat::R8G8_UNORM:
        result = WGPUVertexFormat_Unorm8x2; return true;
    case plume::RenderFormat::R8G8_UINT:
        result = WGPUVertexFormat_Uint8x2; return true;
    case plume::RenderFormat::R8G8_SNORM:
        result = WGPUVertexFormat_Snorm8x2; return true;
    case plume::RenderFormat::R8G8_SINT:
        result = WGPUVertexFormat_Sint8x2; return true;
    case plume::RenderFormat::R16G16_FLOAT:
        result = WGPUVertexFormat_Float16x2; return true;
    case plume::RenderFormat::R16G16B16A16_FLOAT:
        result = WGPUVertexFormat_Float16x4; return true;
    case plume::RenderFormat::R16G16B16A16_UNORM:
        result = WGPUVertexFormat_Unorm16x4; return true;
    case plume::RenderFormat::R16G16B16A16_UINT:
        result = WGPUVertexFormat_Uint16x4; return true;
    case plume::RenderFormat::R16G16B16A16_SNORM:
        result = WGPUVertexFormat_Snorm16x4; return true;
    case plume::RenderFormat::R16G16B16A16_SINT:
        result = WGPUVertexFormat_Sint16x4; return true;
    case plume::RenderFormat::R16G16_UNORM:
        result = WGPUVertexFormat_Unorm16x2; return true;
    case plume::RenderFormat::R16G16_UINT:
        result = WGPUVertexFormat_Uint16x2; return true;
    case plume::RenderFormat::R16G16_SNORM:
        result = WGPUVertexFormat_Snorm16x2; return true;
    case plume::RenderFormat::R16G16_SINT:
        result = WGPUVertexFormat_Sint16x2; return true;
    default:
        return false;
    }
}

bool mapTopology(plume::RenderPrimitiveTopology source, WGPUPrimitiveTopology& result) {
    switch (source) {
    case plume::RenderPrimitiveTopology::POINT_LIST: result = WGPUPrimitiveTopology_PointList; return true;
    case plume::RenderPrimitiveTopology::LINE_LIST: result = WGPUPrimitiveTopology_LineList; return true;
    case plume::RenderPrimitiveTopology::TRIANGLE_LIST: result = WGPUPrimitiveTopology_TriangleList; return true;
    default: return false;
    }
}

bool mapBlendFactor(plume::RenderBlend source, WGPUBlendFactor& result) {
    switch (source) {
    case plume::RenderBlend::ZERO: result = WGPUBlendFactor_Zero; return true;
    case plume::RenderBlend::ONE: result = WGPUBlendFactor_One; return true;
    case plume::RenderBlend::SRC_COLOR: result = WGPUBlendFactor_Src; return true;
    case plume::RenderBlend::INV_SRC_COLOR: result = WGPUBlendFactor_OneMinusSrc; return true;
    case plume::RenderBlend::SRC_ALPHA: result = WGPUBlendFactor_SrcAlpha; return true;
    case plume::RenderBlend::INV_SRC_ALPHA: result = WGPUBlendFactor_OneMinusSrcAlpha; return true;
    case plume::RenderBlend::DEST_COLOR: result = WGPUBlendFactor_Dst; return true;
    case plume::RenderBlend::INV_DEST_COLOR: result = WGPUBlendFactor_OneMinusDst; return true;
    case plume::RenderBlend::DEST_ALPHA: result = WGPUBlendFactor_DstAlpha; return true;
    case plume::RenderBlend::INV_DEST_ALPHA: result = WGPUBlendFactor_OneMinusDstAlpha; return true;
    case plume::RenderBlend::SRC_ALPHA_SAT: result = WGPUBlendFactor_SrcAlphaSaturated; return true;
    default: return false;
    }
}

bool mapBlendOperation(plume::RenderBlendOperation source, WGPUBlendOperation& result) {
    switch (source) {
    case plume::RenderBlendOperation::ADD: result = WGPUBlendOperation_Add; return true;
    case plume::RenderBlendOperation::SUBTRACT: result = WGPUBlendOperation_Subtract; return true;
    case plume::RenderBlendOperation::REV_SUBTRACT: result = WGPUBlendOperation_ReverseSubtract; return true;
    case plume::RenderBlendOperation::MIN: result = WGPUBlendOperation_Min; return true;
    case plume::RenderBlendOperation::MAX: result = WGPUBlendOperation_Max; return true;
    default: return false;
    }
}

bool mapBlendComponent(plume::RenderBlend source, plume::RenderBlend destination,
                       plume::RenderBlendOperation operation, WGPUBlendComponent& result) {
    return mapBlendFactor(source, result.srcFactor) &&
        mapBlendFactor(destination, result.dstFactor) &&
        mapBlendOperation(operation, result.operation);
}

bool mapComparison(plume::RenderComparisonFunction source, WGPUCompareFunction& result) {
    switch (source) {
    case plume::RenderComparisonFunction::NEVER: result = WGPUCompareFunction_Never; return true;
    case plume::RenderComparisonFunction::LESS: result = WGPUCompareFunction_Less; return true;
    case plume::RenderComparisonFunction::EQUAL: result = WGPUCompareFunction_Equal; return true;
    case plume::RenderComparisonFunction::LESS_EQUAL: result = WGPUCompareFunction_LessEqual; return true;
    case plume::RenderComparisonFunction::GREATER: result = WGPUCompareFunction_Greater; return true;
    case plume::RenderComparisonFunction::NOT_EQUAL: result = WGPUCompareFunction_NotEqual; return true;
    case plume::RenderComparisonFunction::GREATER_EQUAL: result = WGPUCompareFunction_GreaterEqual; return true;
    case plume::RenderComparisonFunction::ALWAYS: result = WGPUCompareFunction_Always; return true;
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
    if (pipeline_) wgpuRenderPipelineSetLabel(pipeline_, name.c_str());
}

plume::RenderPipelineProgram GraphicsPipeline::getProgram(const std::string& name) const {
    (void)name;
    return plume::RenderPipelineProgram{};
}

std::unique_ptr<plume::RenderPipeline> createGraphicsPipeline(
    WGPUDevice device, const plume::RenderGraphicsPipelineDesc& desc) {
    if (!device || !desc.vertexShader || !desc.pixelShader ||
        desc.geometryShader ||
        (desc.pipelineLayout && !dynamic_cast<const PipelineLayout*>(desc.pipelineLayout)) ||
        desc.renderTargetCount != 1 || !desc.inputSlots || desc.inputSlotsCount == 0 ||
        !desc.inputElements || desc.inputElementsCount == 0 ||
        desc.stencilEnabled || desc.logicOpEnabled || desc.alphaToCoverageEnabled ||
        desc.dynamicDepthBiasEnabled ||
        (desc.depthEnabled && desc.depthTargetFormat != plume::RenderFormat::D32_FLOAT) ||
        (!desc.depthEnabled && desc.depthWriteEnabled) ||
        (desc.depthTargetFormat != plume::RenderFormat::UNKNOWN &&
         desc.depthTargetFormat != plume::RenderFormat::D32_FLOAT) ||
        (desc.depthEnabled && desc.depthTargetFormat == plume::RenderFormat::UNKNOWN) ||
        desc.multisampling.sampleLocationsEnabled || desc.specConstantsCount != 0 ||
        (desc.renderTargetBlend[0].renderTargetWriteMask & ~uint8_t(0x0F)) != 0 ||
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

    std::vector<WGPUVertexBufferLayout> buffers;
    buffers.reserve(desc.inputSlotsCount);
    for (uint32_t i = 0; i < desc.inputSlotsCount; ++i) {
        const auto& slot = desc.inputSlots[i];
        if (slot.index != i ||
            slot.classification != plume::RenderInputSlotClassification::PER_VERTEX_DATA ||
            slot.stride == 0) return nullptr;
        WGPUVertexBufferLayout layout{};
        layout.arrayStride = slot.stride;
        layout.stepMode = WGPUVertexStepMode_Vertex;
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
    vertexState.entryPoint = vertexShader->entryPointName().empty()
        ? "vs_main" : vertexShader->entryPointName().c_str();
    vertexState.bufferCount = static_cast<uint32_t>(buffers.size());
    vertexState.buffers = buffers.data();

    WGPUBlendState blendState{};
    const auto& sourceBlend = desc.renderTargetBlend[0];
    if (sourceBlend.blendEnabled &&
        (!mapBlendComponent(sourceBlend.srcBlend, sourceBlend.dstBlend,
                            sourceBlend.blendOp, blendState.color) ||
         !mapBlendComponent(sourceBlend.srcBlendAlpha, sourceBlend.dstBlendAlpha,
                            sourceBlend.blendOpAlpha, blendState.alpha))) {
        return nullptr;
    }

    WGPUColorTargetState colorTarget{};
    colorTarget.format = targetFormat;
    colorTarget.blend = sourceBlend.blendEnabled ? &blendState : nullptr;
    colorTarget.writeMask = static_cast<WGPUColorWriteMaskFlags>(
        sourceBlend.renderTargetWriteMask);
    WGPUFragmentState fragmentState{};
    fragmentState.module = pixelShader->handle();
    fragmentState.entryPoint = pixelShader->entryPointName().empty()
        ? "fs_main" : pixelShader->entryPointName().c_str();
    fragmentState.targetCount = 1;
    fragmentState.targets = &colorTarget;

    WGPUDepthStencilState depthState{};
    WGPUDepthStencilState* depthStatePtr = nullptr;
    if (desc.depthTargetFormat != plume::RenderFormat::UNKNOWN) {
        WGPUTextureFormat depthFormat = WGPUTextureFormat_Undefined;
        if (!toWebGPUTextureFormat(desc.depthTargetFormat, depthFormat) ||
            depthFormat != WGPUTextureFormat_Depth32Float) {
            return nullptr;
        }
        depthState.format = depthFormat;
        depthState.depthWriteEnabled = desc.depthEnabled && desc.depthWriteEnabled;
        depthState.depthCompare = desc.depthEnabled
            ? WGPUCompareFunction_Undefined : WGPUCompareFunction_Always;
        if (desc.depthEnabled &&
            !mapComparison(desc.depthFunction, depthState.depthCompare)) {
            return nullptr;
        }
        depthState.stencilFront.compare = WGPUCompareFunction_Always;
        depthState.stencilFront.failOp = WGPUStencilOperation_Keep;
        depthState.stencilFront.depthFailOp = WGPUStencilOperation_Keep;
        depthState.stencilFront.passOp = WGPUStencilOperation_Keep;
        depthState.stencilBack = depthState.stencilFront;
        depthState.stencilReadMask = desc.stencilReadMask;
        depthState.stencilWriteMask = desc.stencilWriteMask;
        depthState.depthBias = desc.depthBias;
        depthState.depthBiasSlopeScale = desc.slopeScaledDepthBias;
        depthState.depthBiasClamp = desc.depthBiasClamp;
        depthStatePtr = &depthState;
    }

    WGPURenderPipelineDescriptor pipelineDesc{};
    if (desc.pipelineLayout) {
        const auto* layout = dynamic_cast<const PipelineLayout*>(desc.pipelineLayout);
        if (!layout || !layout->handle()) return nullptr;
        pipelineDesc.layout = layout->handle();
    }
    pipelineDesc.vertex = vertexState;
    pipelineDesc.fragment = &fragmentState;
    pipelineDesc.primitive.topology = topology;
    pipelineDesc.primitive.cullMode = cullMode;
    pipelineDesc.primitive.frontFace = WGPUFrontFace_CCW;
    pipelineDesc.multisample.count = 1;
    pipelineDesc.multisample.mask = 0xFFFFFFFFu;
    pipelineDesc.depthStencil = depthStatePtr;

    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(device, &pipelineDesc);
    if (!pipeline) return nullptr;
    return std::make_unique<GraphicsPipeline>(pipeline);
}

} // namespace plume_webgpu
