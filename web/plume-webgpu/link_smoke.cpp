#include "plume_webgpu.h"
#include "plume_shader.h"

int main() {
    // Pull the shader adapter object into the link so its Rust/Naga conversion
    // dependency is checked by the final Emscripten link as well.
    auto translated = plume_webgpu::createSPIRVShader(
        nullptr, nullptr, 0, nullptr, plume::RenderShaderFormat::SPIRV);
    auto interface = plume_webgpu::createInterface(nullptr, nullptr, nullptr);
    return (translated || interface) ? 1 : 0;
}
