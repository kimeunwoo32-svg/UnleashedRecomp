# Browser port shell

This directory is an early browser-host prototype for the private `web-port-experiment` branch.

## Run locally

From the repository root, start any static HTTP server, for example:

```bash
python3 -m http.server 8000
```

Then open `http://localhost:8000/web/` in a modern browser.

## What this prototype does

- Checks whether the browser exposes WebGPU, Gamepad, Web Audio, and IndexedDB APIs.
- Reports basic keyboard and controller connection status.
- Lets the user select local game-data files and displays their names and sizes.

## What it does not do

- It does not run Sonic Unleashed.
- It does not parse, upload, or persist selected game data.
- It does not contain game assets, a WebAssembly build, or a ported renderer.

## Next engineering milestone

Build a minimal Emscripten target and connect browser lifecycle, input, audio, and storage adapters. The native renderer and platform services must be ported before the original game can run in this shell.
