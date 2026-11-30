const byId = (id) => document.getElementById(id);
const capabilityList = byId("capabilities");

function addCapability(label, supported, detail) {
  const item = document.createElement("li");
  item.textContent = `${label}: ${supported ? "available" : "not available"} — ${detail}`;
  capabilityList.append(item);
}

capabilityList.replaceChildren();
const webgpu = "gpu" in navigator;
addCapability("WebGPU", webgpu, webgpu ? "graphics test available" : "requires a WebGPU-capable browser and GPU");
addCapability("Gamepad API", "getGamepads" in navigator, "controller input can be polled");
addCapability("Web Audio", "AudioContext" in window || "webkitAudioContext" in window, "audio must be started by a user gesture");
addCapability("IndexedDB", "indexedDB" in window, "browser-local storage is available");

byId("runtime-title").textContent = webgpu ? "WebGPU API detected" : "WebGPU is unavailable";
byId("runtime-message").textContent = webgpu
  ? "Run the diagnostic below to compile a small GPU shader and draw a triangle. This is not the game's renderer."
  : "This browser cannot currently run a WebGPU renderer. The game itself is not included in this shell.";

async function runWebGpuTest() {
  const button = byId("gpu-test");
  const status = byId("gpu-status");
  const canvas = byId("gpu-canvas");
  button.disabled = true;
  status.textContent = "Requesting a WebGPU adapter…";

  try {
    if (!navigator.gpu) throw new Error("WebGPU is not exposed by this browser.");
    const adapter = await navigator.gpu.requestAdapter();
    if (!adapter) throw new Error("No compatible GPU adapter was found.");
    const device = await adapter.requestDevice();
    const context = canvas.getContext("webgpu");
    if (!context) throw new Error("Could not create a WebGPU canvas context.");

    const format = navigator.gpu.getPreferredCanvasFormat();
    context.configure({ device, format, alphaMode: "opaque" });

    const shader = device.createShaderModule({
      code: `
        @vertex fn vertexMain(@builtin(vertex_index) index: u32) -> @builtin(position) vec4f {
          var positions = array<vec2f, 3>(
            vec2f(0.0, 0.72),
            vec2f(-0.72, -0.62),
            vec2f(0.72, -0.62)
          );
          return vec4f(positions[index], 0.0, 1.0);
        }
        @fragment fn fragmentMain() -> @location(0) vec4f {
          return vec4f(0.18, 0.55, 1.0, 1.0);
        }
      `
    });

    const pipeline = device.createRenderPipeline({
      layout: "auto",
      vertex: { module: shader, entryPoint: "vertexMain" },
      fragment: { module: shader, entryPoint: "fragmentMain", targets: [{ format }] },
      primitive: { topology: "triangle-list" }
    });

    const encoder = device.createCommandEncoder();
    const pass = encoder.beginRenderPass({
      colorAttachments: [{
        view: context.getCurrentTexture().createView(),
        clearValue: { r: 0.035, g: 0.055, b: 0.09, a: 1 },
        loadOp: "clear",
        storeOp: "store"
      }]
    });
    pass.setPipeline(pipeline);
    pass.draw(3);
    pass.end();
    device.queue.submit([encoder.finish()]);
    status.textContent = "Success: WebGPU compiled a shader and rendered a triangle. This verifies only the browser GPU path, not the game.";
    byId("runtime-title").textContent = "WebGPU graphics test passed";
  } catch (error) {
    status.textContent = `WebGPU test failed: ${error.message}`;
    byId("runtime-title").textContent = "WebGPU test could not run";
  } finally {
    button.disabled = false;
  }
}

byId("gpu-test").addEventListener("click", runWebGpuTest);

byId("game-files").addEventListener("change", (event) => {
  const files = [...event.target.files];
  if (!files.length) {
    byId("file-status").textContent = "No files selected.";
    return;
  }
  const summary = files.map((file) => `${file.name} (${(file.size / 1024 / 1024).toFixed(1)} MiB)`);
  byId("file-status").textContent = `Selected locally: ${summary.join(", ")}. No data was uploaded or parsed.`;
});

let keyboardSeen = false;
window.addEventListener("keydown", () => {
  keyboardSeen = true;
  updateInputStatus();
}, { once: true });

function updateInputStatus() {
  const pads = navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : [];
  const keyboard = keyboardSeen ? "keyboard: detected" : "keyboard: waiting";
  const gamepad = pads.length ? `gamepad: ${pads.length} connected` : "gamepad: waiting";
  byId("input-status").textContent = `${keyboard} · ${gamepad}`;
}
window.addEventListener("gamepadconnected", updateInputStatus);
window.addEventListener("gamepaddisconnected", updateInputStatus);
setInterval(updateInputStatus, 1000);
