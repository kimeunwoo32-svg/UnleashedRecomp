#include "plume_shader.h"

#include <limits>

namespace plume_webgpu {

Shader::Shader(WGPUShaderModule module) : module_(module) {}

Shader::~Shader() {
    if (module_) {
        wgpuShaderModuleRelease(module_);
        module_ = nullptr;
    }
}

void Shader::setName(const std::string& name) {
    if (!module_) return;
    // WebGPU object labels are diagnostic-only. The pinned Emscripten C API
    // exposes labels through chained descriptors rather than a portable setter,
    // so retain no misleading promise that this changes the native label.
    (void)name;
}

std::unique_ptr<plume::RenderShader> createWGSLShader(
    WGPUDevice device, const char* source, uint64_t sourceSize) {
    if (!device || !source || sourceSize == 0 ||
        sourceSize > uint64_t(std::numeric_limits<size_t>::max())) {
        return nullptr;
    }

    // WGSL is UTF-8 text and the WebGPU descriptor expects a null-terminated
    // string. Copy into owned storage so callers need not provide a terminator.
    std::string wgsl(source, static_cast<size_t>(sourceSize));
    if (wgsl.find('\0') != std::string::npos) return nullptr;

    WGPUShaderModuleWGSLDescriptor wgslDesc{};
    wgslDesc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
    wgslDesc.code = wgsl.c_str();

    WGPUShaderModuleDescriptor desc{};
    desc.nextInChain = &wgslDesc.chain;
    WGPUShaderModule module = wgpuDeviceCreateShaderModule(device, &desc);
    if (!module) return nullptr;

    return std::make_unique<Shader>(module);
}

} // namespace plume_webgpu
