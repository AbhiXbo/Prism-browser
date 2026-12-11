<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.78`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM/codec binaries, zero JavaScript fingerprint injection, zero Python end-user runtime, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.78` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,395`** total (`700` Chromium M159 `0001`–`0700` + `695` Gecko 159 `0001`–`0695`) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules & **`46`** exported `prism_*` C-ABI symbols in `libprism_engine.so` (**`46/46`** test parity) | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`)** | **`155`** native C++20 components (`308` source files / `32,391` lines) & **`114`** standalone C++20 daemon unit test suites | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`346`** real-device physical captures (**`346/346 PASS`**, **`13/13`** synthetic contradictions rejected) + `44` OS-coherent hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Cross-Platform Client & Companion Parity** | Full **Flutter Desktop** (`25` Dart files / `14` screens) + **Android Kotlin** + **iOS Swift** companion contract parity (`0` `app/web/`) | `app/` |

## Highlights

### 1. Wave 25 C-ABI `46/46` Test Parity (`libprism_engine.so`)
- Achieved full **`46/46`** C-ABI test parity across `engine/ffi/prism_cabi.h`, `libprism_engine.so`, and native C++20 verification coverage, explicitly validating the Wave 25 C-ABI exports:
  - `prism_canvas_clamp_text_metrics_px`
  - `prism_http3_validate_qpack_table_cap`
- Maintained all **`35`** standalone ISO C++20 engine overlay modules under `engine/src_overlay/prism/` compiled cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.

### 2. Flutter FFI Pointer-Safety & UI Error-State Audit
- Completed a **Flutter FFI pointer-safety audit** across `app/` (`dart:ffi` native bindings to `libprism_engine`), verifying safe native pointer lifecycle management, deterministic cleanup, boundary validation, and `46/46` symbol alignment.
- Completed a **UI error-state audit** across all **`25`** Dart files and **`14`** Flutter Desktop screens to ensure explicit, user-visible error handling and resilient recovery states with zero silent failures and zero `app/web/` target.

### 3. Android Kotlin & iOS Swift Companion Audit
- Completed an **Android Kotlin & iOS Swift companion audit** verifying cross-platform contract parity across the native control-plane and mobile companion clients (`PrismVpnBridge` / container launcher on Android and profile/vault companion on iOS).
- Confirmed strict adherence to iOS companion platform boundaries (no claimed patched Chromium/Gecko on iOS) and clean-room **`MIT OR Apache-2.0`** licensing.

### 4. Verified Dual-Engine Patches (`1,395`), Native `prismd` (`155` Components / `114` Suites) & Physical Captures (`346`)
- Verified all **`1,395`** clean-room dual-engine patches (**`700`** Chromium M159 `0001`–`0700` + **`695`** Gecko 159 `0001`–`0695`) across `engine/chromium_patches/` and `engine/gecko_patches/`.
- Verified the standalone loopback HTTP/1.1 Control Plane daemon (`daemon/prismd`) at **`155`** native C++20 components (`308` source files / `32,391` lines) and **`114`** standalone C++20 daemon unit test suites.
- Verified the real-device physical capture corpus at **`346`** captures (**`346/346 PASS`** against `tools/capture/prism_capture_schema.json`, **`13/13`** synthetic contradictions rejected) alongside `44` OS-coherent hardware anchors.

## Architectural & Clean-Room Guarantees

- **Zero JavaScript Injection**: All anti-detect coherence lives natively in C++20 inside `engine/` (`--prism-profile=<path>` / `PRISM_PROFILE_PATH`).
- **Zero Stock-Browser Faking**: `EngineRegistry` enforces SHA-256 verification of Prism-patched Chromium/Gecko binaries.
- **Zero Python End-User Runtime**: End users run only native compiled binaries (`prismd`, `libprism_engine`, patched engine, and Flutter/mobile clients).
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)).
