<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.79`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM/codec binaries, zero JavaScript fingerprint injection, zero Python end-user runtime, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.79` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,425`** total (`715` Chromium M159 `0001`–`0715` + `710` Gecko 159 `0001`–`0710`) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules & **`48`** exported `prism_*` C-ABI symbols in `libprism_engine.so` (**`48/48`** test parity) | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`)** | **`159`** native C++20 components & **`118`** standalone C++20 daemon unit test suites | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`358`** real-device physical captures (**`358/358 PASS`**, **`13/13`** synthetic contradictions rejected) + `44` OS-coherent hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Cross-Platform Client & Companion Parity** | Full **Flutter Desktop** / FFI + **Android Kotlin** + **iOS Swift** companion contract parity (`0` `app/web/`) | `app/` |

## Highlights

### 1. Dual-Engine Clean-Room Patches (`1,425`) & C-ABI `48/48` Parity (`libprism_engine.so`)
- Expanded the clean-room dual-engine unified-diff patch corpus to **`1,425`** verified patches (**`715`** Chromium M159 `0001`–`0715` + **`710`** Gecko 159 `0001`–`0710`) across `engine/chromium_patches/` and `engine/gecko_patches/`.
- Expanded the native C-ABI surface in `engine/ffi/prism_cabi.h` and `libprism_engine.so` to **`48`** exported `prism_*` symbols with full **`48/48`** test parity, maintaining all **`35`** standalone ISO C++20 engine overlay modules under `engine/src_overlay/prism/` compiled cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.

### 2. Native C++20 Daemon (`prismd`: `159` Components / `118` Suites) & Real-Device Captures (`358`)
- Expanded the standalone loopback HTTP/1.1 Control Plane daemon (`daemon/prismd`) to **`159`** native C++20 components and **`118`** standalone C++20 daemon unit test suites across `daemon/src/` and `daemon/tests/`.
- Expanded the real-device physical capture corpus to **`358`** captures (**`358/358 PASS`** against `tools/capture/prism_capture_schema.json`, **`13/13`** synthetic contradictions rejected) alongside `44` OS-coherent hardware anchors in `corpus/anchors/`.

### 3. Flutter Desktop, FFI & Mobile Companion Parity
- Maintained full **Flutter Desktop**, **`dart:ffi`**, and **Mobile Companion** contract parity across `app/`, aligning native FFI bindings with all **`48`** exported `prism_*` C-ABI symbols in `libprism_engine` and preserving cross-platform parity across Windows, Linux, macOS, Android Kotlin (`PrismVpnBridge` / container launcher), and iOS Swift (profile/vault companion; no claimed patched Chromium/Gecko on iOS), with zero `app/web/` target.

### 4. CycloneDX 1.5 SBOM & Supply-Chain Transparency
- Added and verified a **CycloneDX 1.5** Software Bill of Materials (SBOM) covering the native C++20 engine, `prismd` daemon, and cross-platform client components, reinforcing transparent clean-room **`MIT OR Apache-2.0`** provenance.

## Architectural & Clean-Room Guarantees

- **Zero JavaScript Injection**: All anti-detect coherence lives natively in C++20 inside `engine/` (`--prism-profile=<path>` / `PRISM_PROFILE_PATH`).
- **Zero Stock-Browser Faking**: `EngineRegistry` enforces SHA-256 verification of Prism-patched Chromium/Gecko binaries.
- **Zero Python End-User Runtime**: End users run only native compiled binaries (`prismd`, `libprism_engine`, patched engine, and Flutter/mobile clients).
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)).
