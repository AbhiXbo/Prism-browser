<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.80`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (permanently locked 2-Layer Native C++20 + Flutter architecture; zero copyleft code, zero JavaScript injection, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.80` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,455/1,455`** valid (`730` Chromium M159 `0001`–`0730` + `725` Gecko 159 `0001`–`0725`, `0` missing/orphan) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules (`23,455` lines) & **`50`** C-ABI symbols milestone (`+2` new symbols) | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`) & Vault** | **`161`** daemon components (`320` source files, `34,277` lines), `+2` new privacy endpoints & **`121`** standalone C++20 daemon unit test files | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`364/364 PASS`** real-device physical captures (`linux`: `103`, `windows`: `100`, `android`: `84`, `macos`: `77`) + **`44`** hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Flutter Desktop, FFI & Mobile Companion** | **`25`** Dart files, **`14`** screens, **`50/50`** C-ABI symbols bound via Dart FFI + Android Kotlin & iOS Swift `PrismDaemonCompanionClient` synced (`0` `app/web/`) | `app/` |

## Highlights

### 1. Dual-Engine Clean-Room Patches (`1,455/1,455`) & `50` C-ABI Symbols Milestone (Wave 27)
- Expanded the clean-room dual-engine C++ patch corpus to **`1,455/1,455`** valid patches (**`730`** Chromium M159 `0001`–`0730` + **`725`** Gecko 159 `0001`–`0725`, with **`0`** missing or orphan entries) across `engine/chromium_patches/` and `engine/gecko_patches/`.
- Reached the **`50` C-ABI symbols milestone** (`+2` newly exported symbols: `prism_webgpu_clamp_workgroup_storage_bytes` and `prism_ua_clamp_hardware_concurrency`), backed by **`35`** C++20 overlay modules (**`23,455`** lines) compiled cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- Published Wave 27 technical research documentation in `docs/ENGINE_DEEP_RESEARCH_WAVE27.md`.

### 2. Native C++20 Daemon (`prismd`: `161` Components / `121` Unit Test Files) & Real-Device Captures (`364/364 PASS`)
- Expanded the loopback-only (`127.0.0.1`) C++20 daemon and vault layer to **`161`** daemon components (**`320`** source files, **`34,277`** lines) and **`121`** standalone C++20 daemon unit test files, enforcing anti-DNS-rebinding `403` and anti-CSRF `403` guards.
- Added **`+2`** new privacy endpoints (`GET /api/v1/privacy/webgpu-workgroup-isolation-guard` and `GET /api/v1/privacy/fpi-tokens-locks-audit`), hardened `relay_summary`, `relay_health`, `audit_summary`, and `storage_budget`, added live end-to-end verification in `tools/tests/test_prismd_webgpu_workgroup_and_fpi_tokens.py`, and updated `docs/PRISMD_API_REFERENCE.md`.
- Expanded the real-device physical capture corpus to **`364/364 PASS`** across all four target platforms (`linux`: **`103`**, `windows`: **`100`**, `android`: **`84`**, `macos`: **`77`**) alongside **`44`** hardware anchors.

### 3. Flutter Desktop, Dart FFI (`50/50`) & Mobile Companion Parity
- Synced the Flutter Desktop client (**`25`** Dart files, **`14`** screens) with **`50/50`** C-ABI symbols bound via Dart FFI (`prism_engine_ffi.dart` + `prism_native_bridge.dart`) and updated the Diagnostics & Native Engine UI, with zero `app/web/` target.
- Synced the Android Kotlin and iOS Swift `PrismDaemonCompanionClient` implementations to **`v0.1.0-alpha.80`**.

### 4. CycloneDX 1.5 SBOM Update
- Updated the **CycloneDX 1.5** Software Bill of Materials (SBOM) for `v0.1.0-alpha.80`, maintaining clean-room **`MIT OR Apache-2.0`** provenance across the native C++20 engine, `prismd` daemon, and Flutter/mobile clients.

## Architectural & Clean-Room Guarantees

- **Permanently Locked 2-Layer Native C++20 + Flutter Architecture**: Native C++20 engine and `prismd` control plane paired with Flutter Desktop and Kotlin/Swift mobile companions, with zero `app/web/` target.
- **Zero JavaScript Injection**: All engine-level isolation and clamping logic resides natively in C++20 compiled with strict `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- **Loopback-Only Control Plane Security**: `prismd` binds strictly to `127.0.0.1` with anti-DNS-rebinding `403` and anti-CSRF `403` enforcement.
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)) with zero copyleft code.
