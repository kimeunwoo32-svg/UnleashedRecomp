# Emscripten smoke test

This is a deliberately isolated build target. It does not modify or compile the native
UnleashedRecomp targets, and it is not the game.

## Prerequisites

Install the Emscripten SDK and activate it in the current shell so `emcmake` and
`emmake` are available.

## Configure and build

From the repository root:

```sh
emcmake cmake -S web/wasm-smoke -B build/web-smoke
cmake --build build/web-smoke
```

The output is `build/web-smoke/index.html` plus generated JavaScript and WebAssembly.
Serve the repository root over HTTP (rather than opening the file directly):

```sh
python3 -m http.server 8000
```

Visit `http://localhost:8000/build/web-smoke/index.html`.

## Automated build

The `.github/workflows/web-smoke.yml` workflow configures and compiles this target
with Emscripten on GitHub Actions, then uploads the generated browser test as an
artifact. The first run must complete successfully before the build is considered
verified.

A successful test displays a frame counter. This validates only the Emscripten
compile/startup/main-loop path. It does not port the game's renderer, audio,
input, asset streaming, or platform services.
