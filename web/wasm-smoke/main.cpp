#include <emscripten.h>

#include <cstdio>

EM_JS(void, show_status, (const char* message), {
    const output = document.getElementById("wasm-status");
    if (output) output.textContent = UTF8ToString(message);
});

static void tick() {
    static unsigned frame = 0;
    char message[96];
    std::snprintf(message, sizeof(message),
                  "WebAssembly main loop is running · frame %u", frame++);
    show_status(message);
}

int main() {
    show_status("WebAssembly module loaded successfully.");
    emscripten_set_main_loop(tick, 60, 0);
    return 0;
}
