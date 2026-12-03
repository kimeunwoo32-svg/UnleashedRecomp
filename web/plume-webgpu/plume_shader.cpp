#include "plume_shader.h"

#include <limits>
#include <cstring>
#include <vector>
#include <utility>

#if defined(__EMSCRIPTEN__)
extern "C" char* unleashed_spv_to_wgsl(const uint8_t* input, size_t inputLen, size_t* outputLen);
extern "C" void unleashed_spv_free_wgsl(char* value);
#endif

namespace plume_webgpu {

Shader::Shader(WGPUShaderModule module, std::string entryPointName)
    : module_(module), entryPointName_(std::move(entryPointName)) {}

Shader::~Shader() {
    if (module_) {
        wgpuShaderModuleRelease(module_);
        module_ = nullptr;
    }
}

void Shader::setName(const std::string& name) {
    if (!module_) return;
    if (module_) wgpuShaderModuleSetLabel(module_, name.c_str());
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

std::unique_ptr<plume::RenderShader> createSPIRVShader(
    WGPUDevice device, const void* code, uint64_t codeSize,
    const char* entryPointName, plume::RenderShaderFormat format) {
    if (!device || !code || !entryPointName || !*entryPointName ||
        format != plume::RenderShaderFormat::SPIRV ||
        codeSize == 0 || (codeSize & 3u) != 0 ||
        codeSize / sizeof(uint32_t) > UINT32_MAX ||
        codeSize > uint64_t(std::numeric_limits<size_t>::max())) {
        return nullptr;
    }

#if defined(__EMSCRIPTEN__)
    // Browser WebGPU consumes WGSL source. Translate the game's cached SPIR-V
    // before creating the WebGPU shader module instead of passing SPIR-V
    // through Emscripten's legacy WebGPU bindings.
    size_t wgslSize = 0;
    char* wgslSource = unleashed_spv_to_wgsl(
        static_cast<const uint8_t*>(code),
        static_cast<size_t>(codeSize),
        &wgslSize);
    if (!wgslSource || wgslSize == 0) {
        if (wgslSource) unleashed_spv_free_wgsl(wgslSource);
        return nullptr;
    }

    WGPUShaderModuleWGSLDescriptor wgslDesc{};
    wgslDesc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
    wgslDesc.code = wgslSource;

    WGPUShaderModuleDescriptor desc{};
    desc.nextInChain = &wgslDesc.chain;
    WGPUShaderModule module = wgpuDeviceCreateShaderModule(device, &desc);
    unleashed_spv_free_wgsl(wgslSource);
    if (!module) return nullptr;
#else
    // Copy into aligned words because the native shader cache exposes opaque
    // byte buffers even though the WebGPU SPIR-V chain requires uint32_t words.
    std::vector<uint32_t> words(static_cast<size_t>(codeSize / sizeof(uint32_t)));
    std::memcpy(words.data(), code, static_cast<size_t>(codeSize));

    WGPUShaderModuleSPIRVDescriptor spirvDesc{};
    spirvDesc.chain.sType = WGPUSType_ShaderModuleSPIRVDescriptor;
    spirvDesc.codeSize = static_cast<uint32_t>(words.size());
    spirvDesc.code = words.data();

    WGPUShaderModuleDescriptor desc{};
    desc.nextInChain = &spirvDesc.chain;
    WGPUShaderModule module = wgpuDeviceCreateShaderModule(device, &desc);
    if (!module) return nullptr;

#endif
    return std::make_unique<Shader>(module, entryPointName);
}

} // namespace plume_webgpu
