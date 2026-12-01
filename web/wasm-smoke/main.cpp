#include <emscripten.h>

#include <cstdio>

EM_JS(void, show_status, (const char* message), {
    const output = document.getElementById("wasm-status");
    if (output) output.textContent = UTF8ToString(message);
});

EM_JS(unsigned, get_arrow_mask, (), {
    return window.unleashedInputMask >>> 0;
});

static void tick() {
    static unsigned frame = 0;
    const unsigned arrows = get_arrow_mask();
    char message[160];
    std::snprintf(message, sizeof(message),
                  "WASM loop · frame %u · arrows U:%c D:%c L:%c R:%c",
                  frame++,
                  (arrows & 1u) ? '1' : '0',
                  (arrows & 2u) ? '1' : '0',
                  (arrows & 4u) ? '1' : '0',
                  (arrows & 8u) ? '1' : '0');
    show_status(message);
}

int main() {
    show_status("WebAssembly module loaded successfully.");
    emscripten_set_main_loop(tick, 60, 0);
    return 0;
}
