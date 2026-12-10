# Real-Device Fidelity Specification — Zero "Fake Device" Artifacts

> **Core Principle:** Never invent synthetic "Frankenstein" fingerprints or inject blind random noise. A real anti-detect browser **captures complete real physical machines** and **replays them natively in C++20** with bounded, physically plausible variation.

## Why Naive Anti-Detect Browsers Look Fake

1. **Blind Random Noise (Entropy Trap):** Adding random noise to Canvas, WebGL, Audio, or ClientRects produces hashes that match zero real hardware/driver combinations on Earth—anti-bot classifiers flag them immediately as tampered.
2. **Shallow 20-Field Profiles:** Spoofing only `userAgent`, `screen`, and `webgl_renderer` leaves 100+ secondary APIs exposing the host machine (WebGL1/2 parameter tables, 40+ GL extensions, `getShaderPrecisionFormat`, WebGPU adapter limits/features, scrollbar width, OS taskbar chrome height, CSS system colors, `SpeechSynthesis` voice lists, `MediaCapabilities`, `Intl` collators, and `AudioContext.baseLatency`).
3. **Cross-Realm Contradictions:** Main window claims Windows 11 while `DedicatedWorker`, `SharedWorker`, `ServiceWorker`, or `iframe` leaks Linux/macOS host values; or `putImageData` write-then-readback returns corrupted pixels.

## Prism Browser's 3-Stage Real-Device Pipeline (Clean-Room MIT/Apache-2.0)

1. **Stage 1 — Real-Device Capture (`tools/capture/`):**
   - Collects complete physical-machine snapshots (150+ attributes: full WebGL1/2 limits & exact extension order, WebGPU adapter limits/features, OS font inventory & `TextMetrics` baselines, AudioContext latency & sample rate, MediaDevices, Speech voices, Screen + OS taskbar/titlebar chrome + scrollbar width, CSS media features, Client Hints, and TLS/HTTP2 profile) from real Windows, macOS, Linux, and Android devices.
2. **Stage 2 — Coherence & Admission Gate (`corpus/validate_corpus.py`):**
   - Rejects any profile with cross-layer contradictions (OS vs GPU backend, OS vs fonts, OS vs scrollbar/DPR, Desktop vs touch points, Proxy vs WebRTC/Timezone/Locale) before admitting it into the corpus.
3. **Stage 3 — Native C++20 Replay (`engine/` + `daemon/prismd`):**
   - `prismd` derives a deterministic, collision-free profile JSON from a verified real-device anchor and passes it natively to patched Chromium M159 or Gecko 159 via `--prism-profile`.
   - Every child process (Browser, Renderer, GPU, Network, Audio, Workers) replays the exact same real physical machine natively in C++20—preserving `putImageData` round-trip fidelity, cloaking `127.0.0.1` loopback control-plane ports, and emitting `isTrusted === true` human-physics input.
