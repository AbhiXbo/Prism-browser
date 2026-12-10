<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.77`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM/codec binaries, zero JavaScript fingerprint injection, zero Python end-user runtime, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.77` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,395`** total (`700` Chromium M159 `0001`–`0700` + `695` Gecko 159 `0001`–`0695`) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules & **`46`** exported `prism_*` C-ABI symbols in `libprism_engine.so` | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`)** | **`155`** native C++20 components (`308` source files / `32,391` lines) & **`114`** standalone C++20 daemon unit test suites | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`346`** real-device physical captures (**`346/346 PASS`**, **`13/13`** synthetic contradictions rejected) + `44` OS-coherent hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Cross-Platform Client & Companion Parity** | Full **Flutter Desktop** (`25` Dart files / `14` screens) + **Android Kotlin** + **iOS Swift** companion contract parity (`0` `app/web/`) | `app/` |

## Highlights

### 1. Dual-Engine `1,395/1,395` Clean-Room Patch Milestone (Waves 24–25)
- Advanced the clean-room native C++ unified-diff patch series from `1,335` (`v0.1.0-alpha.76`) to **`1,395`** verified non-duplicate patches (**`700`** Chromium M159 — reaching the `700` Chromium patch milestone — + **`695`** Gecko 159) across Waves 24 and 25.
- **Wave 24 (`1,365/1,365`)**: Added WebGPU texture format tier anchoring, Canvas 2D `getContextAttributes` `desynchronized`/`colorSpace` anchoring, CSS `prefers-contrast` and `forced-colors` OS anchoring, `FontFaceSet::check`/`load` bundled OS font registry clamping, SVG `feDisplacementMap` subpixel quantization, QUIC `max_idle_timeout`/`initial_max_data` transport parameter anchoring, TLS 1.3 `status_request` OCSP and SCT extension order anchoring, Attribution Reporting FPI header stripping, Shared Storage worklet FPI disable, `fetchLater`/`keepalive` FPI partitioning, WebAudio `AnalyserNode` FFT bin quantization, WebRTC `RTCSctpTransport` `maxMessageSize` anchoring, Wasm Exception Handling stack trace clamping, `Intl.Segmenter` ICU/locale boundary anchoring, and `PerformanceNavigationTiming` `activationStart`/`criticalCHRestart` RFP coarsening ([`docs/ENGINE_DEEP_RESEARCH_WAVE24.md`](./ENGINE_DEEP_RESEARCH_WAVE24.md)).
- **Wave 25 (`1,395/1,395`)**: Added WebGPU shader subgroup size anchoring, Canvas 2D `TextMetrics` `actualBoundingBox`/`fontBoundingBox` `0.25 px` quantization, CSS `inverted-colors` and `prefers-reduced-transparency` OS anchoring, `@font-palette-values`/COLRv1 bundled OS font registry clamping, SVG `feTurbulence` deterministic `float32` rounding, HTTP/3 QPACK max table capacity/blocked streams anchoring, TLS 1.3 ALPS codepoint order anchoring, Speculation Rules prefetch/prerender FPI partitioning, Reporting API/NEL FPI partitioning, Service Worker Static Routing FPI partitioning, WebAudio `ConvolverNode` RMS normalization determinism, WebRTC `RTCCodecStats` `clockRate` anchoring, Wasm `Memory::grow` timing coarsening, `Intl.DurationFormat` ICU/locale anchoring, and `LargestContentfulPaint` RFP timing coarsening ([`docs/ENGINE_DEEP_RESEARCH_WAVE25.md`](./ENGINE_DEEP_RESEARCH_WAVE25.md)).

### 2. C++20 Engine Overlay (`35` Modules) & `46`-Symbol Native C-ABI
- Maintained all **`35`** standalone ISO C++20 engine overlay modules under `engine/src_overlay/prism/` compiled cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
- Expanded `libprism_engine.so` from `42` to **`46`** exported `prism_*` C-ABI symbols, adding:
  - `prism_webaudio_clamp_fft_bin_db`
  - `prism_quic_validate_transport_params_order`
  - `prism_canvas_clamp_text_metrics_px`
  - `prism_http3_validate_qpack_table_cap`

### 3. Native C++20 `prismd` (`155` Components, `114` Standalone C++20 Unit Suites)
- Expanded the standalone loopback HTTP/1.1 Control Plane daemon (`daemon/prismd`) to **`155`** native C++20 components (`308` source files / `32,391` lines) and **`114`** standalone C++20 daemon unit test suites.
- Exposed and verified the new loopback privacy audit endpoints:
  - `GET /api/v1/privacy/svg-tls-record-guard`
  - `GET /api/v1/privacy/webgpu-subgrid-fpi-audit`
  - `GET /api/v1/privacy/vault-passphrase-hygiene`
  - `GET /api/v1/privacy/relay-circuit-entropy-audit`

### 4. Real-Device Physical Captures (`346/346 PASS`)
- Expanded the cross-realm coherent real-device physical capture corpus under `tools/capture/samples/` to **`346`** captures with **`346/346 PASS`** validation against `tools/capture/prism_capture_schema.json` and **`13/13`** synthetic contradictions rejected.

### 5. Flutter Desktop, Android Kotlin & iOS Swift Companion Contract Parity
- Maintained full **Flutter Desktop** (`25` Dart files / `14` screens), **Android Kotlin**, and **iOS Swift** companion contract parity across the native control-plane and mobile companion surfaces, while preserving strict iOS companion boundaries (no claimed patched Chromium/Gecko on iOS) and zero `app/web/` target.

## Architectural & Clean-Room Guarantees

- **Zero JavaScript Injection**: All anti-detect coherence lives natively in C++20 inside `engine/` (`--prism-profile=<path>` / `PRISM_PROFILE_PATH`).
- **Zero Stock-Browser Faking**: `EngineRegistry` enforces SHA-256 verification of Prism-patched Chromium/Gecko binaries.
- **Zero Python End-User Runtime**: End users run only native compiled binaries (`prismd`, `libprism_engine`, patched engine, and Flutter/mobile clients).
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)).
