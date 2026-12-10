<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Release Notes (`v0.1.0-alpha.82`)

**Release Date:** 2026-12-09  
**License:** Dual-licensed under **`MIT OR Apache-2.0`** (permanently locked 2-Layer Native C++20 + Flutter architecture; zero copyleft code, zero JavaScript injection, and zero `app/web/` target).

## Verified Release Metrics

| Subsystem | Verified `v0.1.0-alpha.82` Metric | Authoritative Path |
| :--- | :--- | :--- |
| **Dual-Engine Clean-Room C++ Patches** | **`1,485/1,485`** valid (`745` Chromium M159 `0001`–`0745` + `740` Gecko 159 `0001`–`0740`, `0` missing/orphan) | `engine/chromium_patches/`, `engine/gecko_patches/` |
| **C++20 Engine Overlay & Native C-ABI** | **`35`** C++20 overlay modules (`23,496` lines) & **`52/52`** C-ABI symbols | `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.h` |
| **Native C++20 Daemon (`prismd`) & Vault** | **`165`** daemon components (`328` source files, `35,174` lines) & **`125`** standalone C++20 daemon unit test files | `daemon/src/`, `daemon/tests/` |
| **Real-Device Physical Capture Corpus** | **`376/376 PASS`** real-device physical captures (`linux`: `107`, `windows`: `102`, `android`: `88`, `macos`: `79`) + **`44`** hardware anchors | `tools/capture/samples/`, `corpus/anchors/` |
| **Flutter Desktop, FFI & Mobile Companion** | **`25`** Dart files, **`14`** screens, **`52/52`** C-ABI symbols + Android Kotlin & iOS Swift `PrismDaemonCompanionClient` synced (`0` `app/web/`) | `app/` |

## Highlights

### 1. Native C++20 Daemon (`prismd`) & Vault Expansion (Team 2 Waves 28–29)
- Expanded the loopback-only (`127.0.0.1`) C++20 daemon and vault layer to **`165`** daemon components (**`328`** source files, **`35,174`** lines) and **`125`** standalone C++20 daemon unit test files, compiled cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` with anti-DNS-rebinding `403` and anti-CSRF `403` enforcement.
- Added **`+4`** new privacy endpoints to `prismd` and updated `docs/PRISMD_API_REFERENCE.md`:
  - `GET /api/v1/privacy/webgpu-storage-alignment-guard`
  - `GET /api/v1/privacy/fonts-colr-palette-audit`
  - `GET /api/v1/privacy/scroll-timeline-privacy-guard`
  - `GET /api/v1/privacy/quic-udp-payload-audit`
- Hardened daemon telemetry, proxy, and audit subsystems: `relay_latency_summary`, `proxy_protocol_summary`, `audit_timeline_stats`, `audit_actor_summary`, `fleet_proxy_health`, `proxy_audit`, `audit_export`, and `fleet_audit_digest`.
- Verified **`376/376 PASS`** real-device physical captures across all four target platforms (`linux`: **`107`**, `windows`: **`102`**, `android`: **`88`**, `macos`: **`79`**) alongside **`44`** hardware anchors, backed by live E2E tests `test_prismd_webgpu_alignment_and_colr_palette.py` and `test_prismd_scroll_timeline_and_quic_udp.py`.

### 2. Dual-Engine Clean-Room Patches (`1,485/1,485`) & `52/52` C-ABI Symbols
- Maintained the clean-room dual-engine C++ patch corpus at **`1,485/1,485`** valid patches (**`745`** Chromium M159 `0001`–`0745` + **`740`** Gecko 159 `0001`–`0740`, with **`0`** missing or orphan entries) across `engine/chromium_patches/` and `engine/gecko_patches/`.
- Maintained **`35`** C++20 overlay modules (**`23,496`** lines) and **`52/52`** native C-ABI symbols compiled under strict `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.

### 3. Flutter Desktop, FFI (`52/52`) & Mobile Companion Parity (Team 3)
- Updated the Flutter Desktop client (**`25`** Dart files, **`14`** screens, **`52/52`** C-ABI symbols) across `prism_api_client.dart`, `prism_store.dart`, and `diagnostics_screen.dart` (`API-62..65`), with zero `app/web/` target.
- Synced the Android Kotlin and iOS Swift `PrismDaemonCompanionClient` implementations to **`v0.1.0-alpha.82`** and updated `docs/DESKTOP_RUNNERS_AUDIT.md`.

### 4. CycloneDX 1.5 SBOM Update
- Updated the **CycloneDX 1.5** Software Bill of Materials (SBOM) for `v0.1.0-alpha.82`, preserving clean-room **`MIT OR Apache-2.0`** provenance across the native C++20 engine, `prismd` daemon, and Flutter/mobile clients.

## Architectural & Clean-Room Guarantees

- **Permanently Locked 2-Layer Native C++20 + Flutter Architecture**: Native C++20 engine and `prismd` control plane paired with Flutter Desktop and Kotlin/Swift mobile companions, with zero `app/web/` target.
- **Zero JavaScript Injection**: All engine-level isolation and clamping logic resides natively in C++20 compiled with strict `-std=c++20 -Wall -Wextra -Wpedantic -Werror`.
- **Loopback-Only Control Plane Security**: `prismd` binds strictly to `127.0.0.1` with anti-DNS-rebinding `403` and anti-CSRF `403` enforcement.
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](../LICENSE)) with zero copyleft code.
