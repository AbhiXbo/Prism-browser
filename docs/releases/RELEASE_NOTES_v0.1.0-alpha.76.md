<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.76`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM/codec binaries, zero JavaScript fingerprint injection, zero Python end-user runtime, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.76` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,335`** total (`670` Chromium M159 `0001`–`0670` + `665` Gecko 159 `0001`–`0665`) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules & **`42`** exported `prism_*` C-ABI symbols in `libprism_engine.so` | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`)** | **`151`** native C++20 components & **`110`** standalone C++20 daemon unit test suites | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`334`** real-device physical captures (**`334/334 PASS`**, **`13/13`** synthetic contradictions rejected) + `44` OS-coherent hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Cross-Platform Client & Companion Parity** | Full **Flutter Desktop** + **Android Kotlin** + **iOS Swift** companion contract parity (`0` `app/web/`) | `app/` |

## Highlights

### 1. Dual-Engine `1,335/1,335` Clean-Room Patch Milestone (Waves 22–23)
- Advanced the clean-room native C++ unified-diff patch series from `1,275` (`v0.1.0-alpha.75`) to **`1,335`** verified non-duplicate patches (**`670`** Chromium M159 + **`665`** Gecko 159), crossing the `1,300+` dual-engine patch milestone across Waves 22 and 23.
- **Wave 22 (`1,305/1,305`)**: Added WebGPU subgroup size limits anchoring, Canvas 2D `putImageData` dirty-rect coherence, CSS Scroll-Driven Animations timeline coarsening, CSS Paint Worklet DPR anchoring, SVG `getPointAtLength` path quantization, QUIC `initial_max_streams_bidi` and TLS 1.3 RFC 8449 `record_size_limit` anchoring, `document.domain` / `window.fence.reportEvent` / Periodic Background Sync FPI isolation, WebAudio `BiquadFilterNode` deterministic float32 response, WebRTC RTP header extensions order anchoring, Wasm Memory64 max pages clamping, `Intl.supportedValuesOf` calendars anchoring, and Element Timing API `renderTime` RFP coarsening ([`docs/ENGINE_DEEP_RESEARCH_WAVE22.md`](./ENGINE_DEEP_RESEARCH_WAVE22.md)).
- **Wave 23 (`1,335/1,335`)**: Added WebGPU `maxComputeWorkgroupSize`/`maxComputeInvocationsPerWorkgroup` anchoring, Canvas 2D `Path2D::roundRect` Bezier coherence, CSS subgrid track sizing quantization, CSS `backdrop-filter` blur kernel coherence, SVG `feGaussianBlur` precision coherence, QUIC RFC 9000 `active_connection_id_limit` and TLS 1.3 RFC 8879 `compress_certificate` algorithm order anchoring, Protected Audience API / `navigator.cookieDeprecationLabel` / `StorageAccessHandle` FPI isolation, WebAudio `StereoPannerNode` deterministic equal-power curve, WebRTC ICE candidate pair RTT coarsening, Wasm Tail Call frame depth clamping, `Intl.Collator` sort-key anchoring, and First Input Delay (FID) RFP coarsening ([`docs/ENGINE_DEEP_RESEARCH_WAVE23.md`](./ENGINE_DEEP_RESEARCH_WAVE23.md)).

### 2. C++20 Engine Overlay (`35` Modules) & `42`-Symbol Native C-ABI
- Maintained all **`35`** standalone ISO C++20 engine overlay modules under `engine/src_overlay/prism/` compiled cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
- Expanded `libprism_engine.so` from `38` to **`42`** exported `prism_*` C-ABI symbols, adding:
  - `prism_svg_quantize_path_length_px`
  - `prism_tls_clamp_record_size_limit`
  - `prism_webrtc_coarsen_ice_rtt_ms`
  - `prism_tls_validate_cert_compression_algs`

### 3. Native C++20 `prismd` (`151` Components, `110` Standalone C++20 Unit Suites)
- Expanded the standalone loopback HTTP/1.1 Control Plane daemon (`daemon/prismd`) to **`151`** native C++20 components and **`110`** standalone C++20 daemon unit test suites.
- Exposed and verified the new loopback privacy audit endpoints:
  - `GET /api/v1/privacy/css-media-font-synthesis-guard`
  - `GET /api/v1/privacy/webrtc-wasm-gc-audit`

### 4. Real-Device Physical Captures (`334/334 PASS`)
- Expanded the cross-realm coherent real-device physical capture corpus under `tools/capture/samples/` to **`334`** captures with **`334/334 PASS`** validation against `tools/capture/prism_capture_schema.json` and **`13/13`** synthetic contradictions rejected.

### 5. Flutter Desktop, Android Kotlin & iOS Swift Companion Contract Parity
- Synchronized **Flutter Desktop** (`PrismApiClient`, `DiagnosticsScreen`, `NativeEngineScreen`, and `dart:ffi` bindings), **Android Kotlin**, and **iOS Swift** companion clients to full contract parity for both `GET /api/v1/privacy/css-media-font-synthesis-guard` and `GET /api/v1/privacy/webrtc-wasm-gc-audit`, while preserving strict iOS companion boundaries (no claimed patched Chromium/Gecko on iOS) and zero `app/web/` target.

## Architectural & Clean-Room Guarantees

- **Zero JavaScript Injection**: All anti-detect coherence lives natively in C++20 inside `engine/` (`--prism-profile=<path>` / `PRISM_PROFILE_PATH`).
- **Zero Stock-Browser Faking**: `EngineRegistry` enforces SHA-256 verification of Prism-patched Chromium/Gecko binaries.
- **Zero Python End-User Runtime**: End users run only native compiled binaries (`prismd`, `libprism_engine`, patched engine, and Flutter/mobile clients).
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)).
