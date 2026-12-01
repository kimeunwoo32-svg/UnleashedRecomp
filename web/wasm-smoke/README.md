# Emscripten browser platform smoke test

This is an isolated technical spike. It does not compile the native UnleashedRecomp
targets and is not a playable game build.

## What it checks

- A small C++20 program compiled to WebAssembly and running an Emscripten main loop.
- A C++ WebGPU C-API probe that obtains the Emscripten browser device and queue, creates vertex/index/uniform buffers, and uploads test data.
- A C++ canvas renderer experiment that creates a WebGPU surface for `#gpu-canvas`, builds a WGSL render pipeline, and submits an indexed triangle draw.\n- A reusable `CanvasSurface` lifecycle helper that owns a WebGPU surface, configures/resizes it, acquires the current texture view, presents, and releases acquired resources.
- A standalone plume/WebGPU compatibility policy module that maps a conservative subset of texture formats and buffer usages, rejects invalid mapped-buffer combinations, and explicitly disables unsupported plume capabilities.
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
WebAssembly frame counter. The C++ resource probe exercises buffer creation and queue uploads. The separate
C++ canvas renderer attempts to create a surface, build a WGSL pipeline, and
submit one indexed draw during startup; this is an experimental bring-up path,
not a production renderer. The compatibility self-test checks representative format
and buffer-usage mappings. Its small format enum is intentionally isolated from
plume's public headers: the pinned plume submodule does not yet define an
Emscripten `RenderWindow`, and the mapping layer is not yet wired into
`plume::RenderDevice`.
The C++ status line also reports the four arrow-key bits received from the
browser; this is an input-bridge test, not game controls.

## Automated build

The `.github/workflows/web-smoke.yml` workflow builds this target with Emscripten
and uploads the output as an artifact. A successful CI build proves compilation,
not that WebGPU is available on every browser/device.

## Not implemented

This does not port the game's renderer, audio engine, asset streaming, save system,
or native platform services. No game assets or executable are included.
