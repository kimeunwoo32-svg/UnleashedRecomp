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

class Shader final : public plume::RenderShader {
public:
    explicit Shader(WGPUShaderModule module);
    ~Shader() override;

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void setName(const std::string& name) override;
    WGPUShaderModule handle() const { return module_; }

private:
    WGPUShaderModule module_ = nullptr;
};

} // namespace plume_webgpu
