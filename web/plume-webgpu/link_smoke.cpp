#include "plume_webgpu.h"

int main() {
    // Exercise the adapter factory symbol and ensure the full static backend
    // can be linked into an Emscripten browser executable. A null host is
    // intentionally rejected; browser runtime initialization is tested later.
    auto interface = plume_webgpu::createInterface(nullptr, nullptr, nullptr);
    return interface ? 1 : 0;
}
