#include <emscripten.h>

#include <cstdio>

extern "C" const char* run_webgpu_cpp_probe();
extern "C" const char* run_webgpu_cpp_canvas_renderer();
namespace plume_webgpu { const char* runCompatibilitySelfTest(); }

EM_JS(void, show_status, (const char* message), {
    const output = document.getElementById("wasm-status");
    if (output) output.textContent = UTF8ToString(message);
});

EM_JS(unsigned, get_arrow_mask, (), {
    return window.unleashedInputMask >>> 0;
});

static const char* gpu_status = "WebGPU C++ probe has not run.";

static void tick() {
    static unsigned frame = 0;
    const unsigned arrows = get_arrow_mask();
    char message[384];
    std::snprintf(message, sizeof(message),
                  "%s\nWASM loop · frame %u · arrows U:%c D:%c L:%c R:%c",
                  gpu_status,
                  frame++,
                  (arrows & 1u) ? '1' : '0',
                  (arrows & 2u) ? '1' : '0',
                  (arrows & 4u) ? '1' : '0',
                  (arrows & 8u) ? '1' : '0');
    show_status(message);
}

int main() {
    const char* resourceStatus = run_webgpu_cpp_probe();
    const char* renderStatus = run_webgpu_cpp_canvas_renderer();
    const char* compatibilityStatus = plume_webgpu::runCompatibilitySelfTest();
    static char startupMessage[768];
    std::snprintf(startupMessage, sizeof(startupMessage), "%s\n%s\n%s", resourceStatus, renderStatus, compatibilityStatus);
    gpu_status = startupMessage;
    show_status(gpu_status);
    emscripten_set_main_loop(tick, 60, 0);
    return 0;
}
