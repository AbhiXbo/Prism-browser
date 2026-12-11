<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.81`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (permanently locked 2-Layer Native C++20 + Flutter architecture; zero copyleft code, zero JavaScript injection, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.81` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,485/1,485`** valid (`745` Chromium M159 `0001`–`0745` + `740` Gecko 159 `0001`–`0740`, `0` missing/orphan) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules (`23,496` lines) & **`52`** C-ABI symbols (`+2` new symbols) | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`) & Vault** | **`161`** daemon components (`320` source files, `34,277` lines) & **`121`** standalone C++20 daemon unit test files | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`364/364 PASS`** real-device physical captures (`linux`: `103`, `windows`: `100`, `android`: `84`, `macos`: `77`) + **`44`** hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Flutter Desktop, FFI & Mobile Companion** | **`25`** Dart files, **`14`** screens, **`52/52`** C-ABI symbols bound via Dart FFI + Android Kotlin & iOS Swift `PrismDaemonCompanionClient` synced (`0` `app/web/`) | `app/` |

## Highlights

### 1. Dual-Engine Clean-Room Patches (`1,485/1,485`) & `52` C-ABI Symbols (Team 1 Wave 28)
- Expanded the clean-room dual-engine C++ patch corpus to **`1,485/1,485`** valid patches (**`745`** Chromium M159 `0001`–`0745` + **`740`** Gecko 159 `0001`–`0740`, with **`0`** missing or orphan entries) across `engine/chromium_patches/` and `engine/gecko_patches/`.
- Expanded the native C-ABI surface to **`52` C-ABI symbols** (`+2` newly exported symbols: `prism_webgpu_clamp_storage_buffer_alignment` and `prism_fonts_clamp_colr_palette_entries`), backed by **`35`** C++20 overlay modules (**`23,496`** lines; enhanced `webgpu/prism_webgpu_adapter`, `fonts/prism_fonts_metrics`, and `rects/prism_client_rects`) compiled cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- Published Wave 28 technical research documentation in `docs/ENGINE_DEEP_RESEARCH_WAVE28.md` (**`240`** lines, **`45 KB`**).

### 2. Native C++20 Daemon (`prismd`: `161` Components / `121` Unit Test Files) & Real-Device Captures (`364/364 PASS`)
- Maintained the loopback-only (`127.0.0.1`) C++20 daemon and vault layer at **`161`** daemon components (**`320`** source files, **`34,277`** lines) and **`121`** standalone C++20 daemon unit test files, enforcing anti-DNS-rebinding `403` and anti-CSRF `403` guards.
- Verified **`364/364 PASS`** real-device physical captures across all four target platforms (`linux`: **`103`**, `windows`: **`100`**, `android`: **`84`**, `macos`: **`77`**) alongside **`44`** hardware anchors.

### 3. Flutter Desktop, Dart FFI (`52/52`) & Mobile Companion Parity (Team 3)
- Synced the Flutter Desktop client (**`25`** Dart files, **`14`** screens) with **`52/52`** C-ABI symbols bound via Dart FFI (`prism_engine_ffi.dart` + `prism_native_bridge.dart`) and synced `native_engine_screen.dart`, with zero `app/web/` target.
- Synced the Android Kotlin and iOS Swift `PrismDaemonCompanionClient` implementations to **`v0.1.0-alpha.81`** and updated `docs/DESKTOP_RUNNERS_AUDIT.md`.

### 4. CycloneDX 1.5 SBOM Update
- Updated the **CycloneDX 1.5** Software Bill of Materials (SBOM) for `v0.1.0-alpha.81`, maintaining clean-room **`MIT OR Apache-2.0`** provenance across the native C++20 engine, `prismd` daemon, and Flutter/mobile clients.

## Architectural & Clean-Room Guarantees

- **Permanently Locked 2-Layer Native C++20 + Flutter Architecture**: Native C++20 engine and `prismd` control plane paired with Flutter Desktop and Kotlin/Swift mobile companions, with zero `app/web/` target.
- **Zero JavaScript Injection**: All engine-level isolation and clamping logic resides natively in C++20 compiled with strict `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- **Loopback-Only Control Plane Security**: `prismd` binds strictly to `127.0.0.1` with anti-DNS-rebinding `403` and anti-CSRF `403` enforcement.
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)) with zero copyleft code.
