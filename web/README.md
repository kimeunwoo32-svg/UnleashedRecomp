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

## Open it on a Chromebook without a terminal

A GitHub Pages workflow is already provided at
`.github/workflows/deploy-browser-shell.yml`. To publish this browser shell:

1. Open the repository's **Settings → Pages** page.
2. Under **Build and deployment → Source**, choose **GitHub Actions**.
3. Open the repository's **Actions** tab.
4. Select **Publish browser shell to GitHub Pages**, choose the
   `web-port-experiment` branch under **Run workflow**, and run it.
5. When the deployment finishes successfully, open
   `https://kimeunwoo32-svg.github.io/UnleashedRecomp/`.

This publishes only the static `web/` browser shell. It does not build or run
Sonic Unleashed, and it does not include game data.
