const byId = (id) => document.getElementById(id);
const capabilityList = byId("capabilities");

function addCapability(label, supported, detail) {
  const item = document.createElement("li");
  item.textContent = `${label}: ${supported ? "available" : "not available"} — ${detail}`;
  capabilityList.append(item);
}

capabilityList.replaceChildren();
const webgpu = "gpu" in navigator;
addCapability("WebGPU", webgpu, webgpu ? "adapter request can be tested" : "a WebGPU-capable browser and GPU are required");
addCapability("Gamepad API", "getGamepads" in navigator, "controller input can be polled");
addCapability("Web Audio", "AudioContext" in window || "webkitAudioContext" in window, "audio must be started by a user gesture");
addCapability("IndexedDB", "indexedDB" in window, "browser-local storage is available");

byId("runtime-title").textContent = webgpu
  ? "WebGPU API detected"
  : "WebGPU is unavailable";
byId("runtime-message").textContent = webgpu
  ? "The browser exposes WebGPU. The game's renderer has not been ported or connected yet."
  : "This browser cannot currently run a WebGPU renderer. The game itself is not included in this shell.";

if (webgpu) {
  navigator.gpu.requestAdapter().then((adapter) => {
    if (!adapter) {
      byId("runtime-message").textContent = "WebGPU exists, but no compatible adapter was found.";
    }
  }).catch(() => {
    byId("runtime-message").textContent = "The browser could not initialize a WebGPU adapter.";
  });
}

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
