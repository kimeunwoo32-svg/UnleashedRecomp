#pragma once

#include "plume_render_interface.h"
#include <webgpu/webgpu.h>

#include <memory>
#include <string>

namespace plume_webgpu {

// Creates a plume RenderShader from WGSL source text.
// This explicit entry point avoids confusing WGSL with plume's existing
// UNKNOWN/DXIL/SPIR-V/Metal shader formats.
std::unique_ptr<plume::RenderShader> createWGSLShader(
    WGPUDevice device, const char* source, uint64_t sourceSize);
std::unique_ptr<plume::RenderShader> createSPIRVShader(
    WGPUDevice device, const void* code, uint64_t codeSize,
    const char* entryPointName, plume::RenderShaderFormat format);

class Shader final : public plume::RenderShader {
public:
    explicit Shader(WGPUShaderModule module, std::string entryPointName = {});
    ~Shader() override;

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void setName(const std::string& name) override;
    WGPUShaderModule handle() const { return module_; }
    const std::string& entryPointName() const { return entryPointName_; }

private:
    WGPUShaderModule module_ = nullptr;
    std::string entryPointName_;
};

} // namespace plume_webgpu
