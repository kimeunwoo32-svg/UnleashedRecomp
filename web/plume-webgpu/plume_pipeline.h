#pragma once

#include "plume_render_interface.h"
#include <webgpu/webgpu.h>

#include <string>

namespace plume_webgpu {

class GraphicsPipeline final : public plume::RenderPipeline {
public:
    explicit GraphicsPipeline(WGPURenderPipeline pipeline);
    ~GraphicsPipeline() override;
    GraphicsPipeline(const GraphicsPipeline&) = delete;
    GraphicsPipeline& operator=(const GraphicsPipeline&) = delete;

    void setName(const std::string& name) override;
    plume::RenderPipelineProgram getProgram(const std::string& name) const override;
    WGPURenderPipeline handle() const { return pipeline_; }

private:
    WGPURenderPipeline pipeline_ = nullptr;
};

// Deliberately narrow first slice: one color target, WGSL entry points
// vs_main/fs_main, no descriptors, depth, blending, or multisampling.
std::unique_ptr<plume::RenderPipeline> createGraphicsPipeline(
    WGPUDevice device, const plume::RenderGraphicsPipelineDesc& desc);

} // namespace plume_webgpu
