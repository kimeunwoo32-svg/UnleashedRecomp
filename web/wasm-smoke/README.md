# Emscripten browser platform smoke test

This is an isolated technical spike. It does not compile the native UnleashedRecomp
targets and is not a playable game build.

## What it checks

- A small C++20 program compiled to WebAssembly and running an Emscripten main loop.
- A C++ WebGPU C-API probe that obtains the Emscripten browser device and queue, creates vertex/index/uniform buffers, and uploads test data.
- A separate user-triggered JavaScript WebGPU test that compiles a WGSL shader and draws a triangle.
- Browser keyboard and Gamepad API event detection in the page shell.
- Arrow-key state passed from JavaScript into the C++ WebAssembly main loop through an `EM_JS` bridge.

## Prerequisites

Install and activate the Emscripten SDK so `emcmake` and `emmake` are available.

## Configure and build

From the repository root:

```sh
emcmake cmake -S web/wasm-smoke -B build/web-smoke
cmake --build build/web-smoke
python3 -m http.server 8000
```

Open `http://localhost:8000/build/web-smoke/index.html`.

WebGPU requires a supported browser, GPU, and secure context (localhost is treated
as secure by modern browsers). The JavaScript WebGPU triangle test is independent of the
WebAssembly frame counter. The C++ WebGPU probe exercises resource creation and
queue uploads, but does not yet create a render pipeline or present a frame.
The C++ status line also reports the four arrow-key bits received from the
browser; this is an input-bridge test, not game controls.

## Automated build

The `.github/workflows/web-smoke.yml` workflow builds this target with Emscripten
and uploads the output as an artifact. A successful CI build proves compilation,
not that WebGPU is available on every browser/device.

## Not implemented

This does not port the game's renderer, audio engine, asset streaming, save system,
or native platform services. No game assets or executable are included.
