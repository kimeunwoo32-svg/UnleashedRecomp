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

The output is `build/web-smoke/index.html`. Serve it over HTTP (rather than opening
the file directly), then open it in a browser:

```sh
python3 -m http.server 8000
```

Visit `http://localhost:8000/build/web-smoke/`.

A successful test displays a frame counter. This validates only the Emscripten
compile/startup/main-loop path. It does not port the game's renderer, audio,
input, asset streaming, or platform services.
