<!--
SPDX-License-Identifier: MIT OR Apache-2.0
Copyright (c) 2026 Prism Browser Contributors.
-->

# Prism Browser — Architecture Overview

**Release Baseline:** `v0.1.0-alpha.25`
**License:** Dual-licensed under **MIT OR Apache-2.0** (`LICENSE`)
**Contract:** Permanently locked 2-Layer Native Architecture (see [`AGENTS.md`](../AGENTS.md))

Prism Browser is a clean-room, open-source anti-detect browser engineered around a strict **2-Layer Native Architecture** (C++20 engine + C++20 daemon + Flutter UI), supported by an isolated **Layer 3** Python Dev/CI toolchain. All fingerprint coherence, cryptographic storage, proxy authentication, and process isolation execute natively in compiled C++20 binaries—with **zero JavaScript fingerprint injection**, **zero Python end-user runtime**, **zero stock-browser faking**, and **zero `app/web/` target**.

## Release Metrics (`v0.1.0-alpha.25`)

| Architectural Surface | Count | Location / Breakdown |
| --- | --- | --- |
| **C++20 Engine Overlay Modules** | **35** | `engine/src_overlay/prism/` |
| **C-ABI Exported Symbols** | **18** | `engine/ffi/libprism_engine` (`prism_cabi.{h,cc}`) |
| **Native C++ Browser Patches** | **355** | **180** Chromium M159 (`engine/chromium_patches/`) + **175** Gecko 159 (`engine/gecko_patches/`) |
| **C++20 `prismd` Daemon Components** | **49** | `daemon/src/` |
| **C++20 Daemon Unit Suites** | **17** | `daemon/tests/` |
| **C++20 Engine Test Suites** | **3** | `engine/tests/` |
| **Real-Device Hardware Captures** | **90** | `tools/capture/samples/` |

---

## System Topology

```mermaid
flowchart TD
    subgraph L2B["Layer 2B: Profile Manager UI (app/ — Flutter / Dart)"]
        DESK["Desktop UI (Windows / Linux / macOS)"]
        AND["Android Native (PrismContainerBridge.kt + Custom Container)"]
        IOS["iOS Companion Only (PrismSyncCompanionBridge.swift — Profile & Vault Sync)"]
    end

    subgraph L2A["Layer 2A: Native Control Plane Daemon (daemon/prismd — 49 C++20 Components)"]
        HTTP["Loopback HTTP/1.1 API (127.0.0.1:17777 /api/v1/*)"]
        VAULT["OpenSSL AES-256-GCM Vault & E2EE Sync"]
        STORE["Atomic fsync+rename Profile Store, Bundles & Snapshots"]
        PROXY["Loopback HTTP + SOCKS5 Auth Proxy Relay"]
        LAUNCH["POSIX Process Launcher & SHA-256 EngineRegistry"]
        AUDIT["SHA-256 Hash-Chained Audit Ledger & Diagnostics"]
    end

    subgraph L1["Layer 1: Native Anti-Detect Browser Engine (engine/ — C++20)"]
        MODS["35 Standalone C++20 Overlay Modules (engine/src_overlay/prism/)"]
        FFI["C-ABI Shared Library (libprism_engine — 18 Symbols)"]
        PATCH["355 Native C++ Patches (180 Chromium M159 + 175 Gecko 159)"]
    end

    subgraph L3["Layer 3: Dev/CI Tooling Only (tools/ & corpus/ — Python 3.10+)"]
        CAP["Real-Device Capture Collector & 90-Capture Corpus Validator"]
        QA["SBOM Generator, 355-Patch Verifier & QA Auditor"]
        E2E["Native E2E, Security Fuzz, 17 Daemon + 3 Engine C++20 Suites"]
    end

    DESK -->|"Loopback HTTP/1.1"| HTTP
    DESK -->|"dart:ffi"| FFI
    AND -->|"Container Launch + VPN Bridge"| PATCH
    IOS -.->|"Encrypted Vault Sync Only"| VAULT

    HTTP --> STORE
    HTTP --> VAULT
    HTTP --> PROXY
    HTTP --> LAUNCH
    HTTP --> AUDIT

    L2A -->|"Direct C++20 Static Link"| MODS
    FFI --> MODS
    LAUNCH -->|"--prism-profile=prism_profile.json"| PATCH
    PROXY -->|"Per-Profile Loopback Port"| PATCH

    L3 -.->|"Build, Verify & Test (Never Shipped to End Users)"| L1
    L3 -.->|"Build, Verify & Test (Never Shipped to End Users)"| L2A
    L3 -.->|"Static & Contract Verification"| L2B
```

---

## 1. Layer 1 — Native Anti-Detect Browser Engine (`engine/` — C++20)

Layer 1 implements all deterministic fingerprint coherence, hardware-surface gating, and browser-level isolation directly in C++20. Every translation unit compiles under strict warnings-as-errors: `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.

### 1.1 35 Standalone C++20 Overlay Modules (`engine/src_overlay/prism/`)

The overlay is organized into **35 self-contained C++20 modules** built via `BUILD.gn` (for browser trees) and direct Makefile/CMake targets (for `libprism_engine` and `prismd`):

| Subsystem Group | Modules (`engine/src_overlay/prism/<dir>/`) |
| --- | --- |
| **Profile & Identity** | `profile_loader`, `ua`, `intl`, `timezone`, `geolocation`, `plugins` |
| **Graphics & Layout** | `canvas`, `webgl`, `webgl2`, `webgpu`, `webgpu_wgsl`, `fonts`, `rects`, `screen`, `keyboard_css` |
| **Audio & Media** | `audio`, `media`, `speech`, `webcodecs`, `webrtc`, `webrtc_codec` |
| **Network & Transport** | `tls` (JA4 profile coherence), `socks5_media_caps` (RFC 1929 & media capability gating) |
| **Hardware & Peripherals** | `hardware_bus` (NFC/Serial/MIDI guard), `peripheral` (USB/HID/Bluetooth), `sensors`, `secondary` (Battery/Gamepad/Speech) |
| **Runtime, Timing & Security** | `timing`, `math`, `wasm_simd`, `storage`, `clipboard`, `autofill_vault`, `webauthn_fido2`, `cursor_biometrics` |

### 1.2 18-Symbol C-ABI Shared Library (`engine/ffi/libprism_engine`)

`engine/ffi/prism_cabi.{h,cc}` compiles the 35 overlay modules into a platform shared library (`libprism_engine.so` on Linux, `.dylib` on macOS, `.dll` on Windows) exporting **18 `extern "C"` symbols** with a uniform `PrismCabiError` return contract (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`):

- **Metadata (2):** `prism_engine_version`, `prism_engine_module_count`
- **Biometrics & Isolation (3):** `prism_biometrics_generate_trajectory`, `prism_autofill_check_scope`, `prism_webauthn_test_isolation`
- **Hardware & Determinism (5):** `prism_hardware_bus_is_blocked`, `prism_canvas_verify_determinism`, `prism_audio_verify_determinism`, `prism_rects_verify_determinism`, `prism_timing_clamp_microseconds`
- **Coherence & Policy Validators (8):** `prism_tls_validate_ja4_profile`, `prism_fonts_verify_os_allowlist`, `prism_webrtc_check_policy`, `prism_timezone_validate_iana`, `prism_screen_validate_geometry`, `prism_webgl_validate_pair`, `prism_ua_validate_coherence`, `prism_storage_validate_quota_tier`

Both Flutter Desktop (`dart:ffi`) and `prismd` invoke these native implementations directly—eliminating duplicated validation logic across languages.

### 1.3 355 Native C++ Patches (`engine/chromium_patches/` & `engine/gecko_patches/`)

Prism maintains **355 clean-room native C++ unified-diff patches** spanning **180 Chromium M159** patches (`engine/chromium_patches/`) and **175 Firefox/Gecko 159** patches (`engine/gecko_patches/`), applied reproducibly via `engine/prism_patcher.py`. Patches hook rendering, WebGL/WebGPU, audio, fonts, TLS/JA4, WebRTC, Client Hints, peripheral buses, and per-profile storage directly inside the browser engine rather than injecting JavaScript at page load.

**Real Engine Targets:** Desktop (**Windows x64**, **Linux x64**, **macOS arm64**) and **Android** (custom patched Chromium / GeckoView).

### 1.4 3 Native C++20 Engine Test Suites (`engine/tests/`)

The native engine is validated directly in C++20 by **3 engine test suites** (`test_prism_cpp20_overlay_modules.cc`, `test_prism_cpp20_adversarial_stress.cc`, and `test_prism_cpp20_memory_and_latency.cc`) verifying overlay determinism, adversarial stress resilience, and memory/latency bounds alongside the `engine/ffi/` C-ABI stress harness.

---

## 2. Layer 2A — Standalone Native Control Plane Daemon (`daemon/prismd` — 49 C++20 Components)

Layer 2A is compiled from **49 C++20 components** under `daemon/src/` into a **single standalone native C++20 binary (`daemon/prismd`)** that links directly against `engine/src_overlay/prism/`, `engine/ffi/prism_cabi.cc`, and OpenSSL `libcrypto`. **End users require zero Python runtime** to install or operate Prism Browser.

### Core Subsystems (`daemon/src/` — 49 C++20 Components)

- **Strict Loopback HTTP/1.1 Control Plane & Rate Limiting (`http_server.{h,cc}`, `rate_limiter.{h,cc}`, `main.cc`):**
  Binds exclusively to `127.0.0.1:17777` serving `/api/v1/*`. Enforces a hardened loopback security perimeter: rejects non-loopback `Host` headers with HTTP `403` (anti-DNS-rebinding), rejects `Sec-Fetch-Site: cross-site` requests with HTTP `403` (anti-CSRF), and enforces per-endpoint loopback rate limiting.
- **OpenSSL AES-256-GCM Vault, Bundles & E2EE Sync (`crypto_vault.{h,cc}`, `sync_bundle.{h,cc}`, `profile_bundle.{h,cc}`, `backup_verifier.{h,cc}`):**
  Derives encryption keys via OpenSSL PBKDF2-HMAC-SHA256 and encrypts profile secrets, portable profile bundles, and cross-device sync envelopes into authenticated AES-256-GCM payloads (`salt_hex`, `iv_hex`, `tag_hex`, `ciphertext_hex`) with SHA-256 digest and backup bundle verification.
- **Loopback HTTP + SOCKS5 Authenticated Proxy Relay (`proxy_relay.{h,cc}`, `proxy_probe.{h,cc}`, `proxy_bulk_parser.{h,cc}`, `relay_summary.{h,cc}`):**
  Spawns per-profile local loopback proxy listeners that terminate browser traffic and forward it over authenticated upstream `http` or `socks5` tunnels natively in C++20—eliminating browser proxy-auth extensions. Includes a non-blocking TCP proxy prober, bulk proxy parser, and live relay summaries.
- **POSIX Process Launcher & SHA-256 Engine Registry (`process_launcher.{h,cc}`, `engine_manifest.{h,cc}`, `engine_summary.{h,cc}`):**
  Verifies SHA-256 digests of registered Prism-patched Chromium/Gecko binaries before launch and fails explicitly if no verified patched engine is present (zero stock-browser faking). Launches isolated browser instances via POSIX process controls (`fork`/`exec`) with per-profile `--prism-profile=<path/to/prism_profile.json>`, isolated user data directories, and bound loopback proxy ports.
- **Tamper-Evident SHA-256 Audit Ledger, Diagnostics & Readiness (`audit_ledger.{h,cc}`, `audit_query.{h,cc}`, `audit_summary.{h,cc}`, `health_diagnostics.{h,cc}`, `readiness_report.{h,cc}`, `daemon_stats.{h,cc}`):**
  Maintains a persisted, append-only hash-chained ledger (`seq`, `timestamp_utc`, `event`, `detail`, `prev_hash`, `hash`) where each entry commits to the previous SHA-256 digest, with filtered audit querying and summaries. `GET /api/v1/diagnostics` and `GET /api/v1/readiness` aggregate module count, registered engine tamper status, audit chain integrity, and host platform readiness gates.
- **Crash-Safe Profile Store, Hardware Anchors & Fleet Operations (`profile_store.{h,cc}`, `profile_tags.{h,cc}`, `tag_query.{h,cc}`, `tag_catalog.{h,cc}`, `profile_naming.{h,cc}`, `profile_ops.{h,cc}`, `profile_search.{h,cc}`, `profile_diff.{h,cc}`, `profile_validator.{h,cc}`, `profile_snapshot.{h,cc}`, `snapshot_ops.{h,cc}`, `snapshot_retention.{h,cc}`, `policy_engine.{h,cc}`, `collision_audit.{h,cc}`, `fleet_summary.{h,cc}`, `batch_status.{h,cc}`, `export_manifest.{h,cc}`, `anchor_catalog.{h,cc}`, `anchor_lookup.{h,cc}`, `anchor_compat.{h,cc}`, `anchor_recommender.{h,cc}`, `anchor_stats.{h,cc}`, `device_capture.{h,cc}`, `capture_ops.{h,cc}`, `capture_summary.{h,cc}`, `totp_rfc6238.{h,cc}`, `cookie_parser.{h,cc}`):**
  Persists profiles and metadata atomically via `fsync` + `rename`, and provides isolated profile naming, cloning, diffing, tag/group querying and cataloging, schema validation, signed snapshots with retention policies, launch policy enforcement, fleet fingerprint collision auditing, batch status reporting, export manifests, hardware anchor catalog/lookup/compatibility/recommendation/statistics checks, real-device capture ingestion and summaries, RFC 6238 TOTP generation, and Netscape cookie parsing.
- **Native Daemon Verification (`daemon/tests/` — 17 C++20 Unit Suites):**
  **17 standalone C++20 unit test suites** exercise storage atomicity, crypto vault envelopes, rate limiting, anchor lookup/compatibility/recommendation, tag catalogs, profile bundles/validation, readiness and backup verification, fleet summaries, batch status and audit queries, snapshot retention and relay management, capture summaries and tag queries, export manifests, cookies/stats, and TOTP generation directly against the compiled daemon components.

---

## 3. Layer 2B — Cross-Platform Profile Manager UI (`app/` — Flutter / Dart)

Layer 2B (`prism_studio`) is a Flutter application (`sdk: '>=3.5.0 <4.0.0'`, `flutter: '>=3.24.0'`) with **zero third-party Dart dependencies** in `app/pubspec.yaml`—relying strictly on the Flutter SDK and Dart standard libraries.

### Platform Targets & Boundaries

| Target | Directory / Bridge | Capabilities & Architectural Boundary |
| --- | --- | --- |
| **Desktop** | `app/windows/`, `app/linux/`, `app/macos/` | Full Profile Manager UI. Communicates with `prismd` over loopback HTTP (`app/lib/core/api/prism_api_client.dart`) and invokes `libprism_engine` directly via `dart:ffi` (`app/lib/core/native/prism_engine_ffi.dart`). |
| **Android (Native)** | `app/android/`, `app/mobile_bridges/android/PrismContainerBridge.kt` | Native mobile engine target using Kotlin `PrismContainerBridge` / `PrismVpnBridge` and custom patched Chromium/GeckoView isolated containers. |
| **iOS (Companion Only)** | `app/ios/`, `app/mobile_bridges/ios/PrismSyncCompanionBridge.swift` | **Companion App only** for profile management and E2EE vault sync. Respects Apple WebKit platform rules and never claims patched Chromium or Gecko executes on iOS. |
| **Web (`app/web/`)** | *Permanently forbidden* | **Zero `app/web/` directory.** An anti-detect browser engine cannot run inside another browser tab; QA gates fail if `app/web/` is created. |

---

## 4. Layer 3 — Developer & CI Tooling (`tools/` & `corpus/` — Python 3.10+ Dev/CI Only)

Python 3.10+ is strictly confined to developer workflows, release engineering, and CI verification. It is **never bundled with or required by** end-user Prism Browser installations.

- **Real-Device Capture Collector & Corpus Validator (`tools/capture/`, `corpus/`):**
  `tools/capture/collect_device.py` and `tools/capture/validate_capture_corpus.py` collect and validate **90 real-device hardware captures** (`tools/capture/samples/`) against `tools/capture/prism_capture_schema.json`, paired with adversarial leak simulation (`adversarial_leak_sim.py`) and OS-coherent hardware anchor validation (`corpus/anchors/` + `corpus/validate_corpus.py`).
- **SBOM & Coverage Generators (`tools/generate_sbom.py`, `tools/generate_coverage_matrix.py`, `tools/verify_patch_series.py`):**
  Generates release Software Bill of Materials (`docs/SBOM_V010.json`), verifies all **355 native C++ patches** (**180 Chromium M159** in `engine/chromium_patches/` and **175 Gecko 159** in `engine/gecko_patches/`) for missing/invalid/orphan entries, and audits fingerprint surface coverage.
- **Repository QA & Clean-Room Auditor (`tools/audit_repo_qa.py`, `tools/run_all_checks.py`):**
  Stdlib-only Python auditor verifying governance files, absence of `app/web/`, zero forbidden clean-room/compliance terms, zero proprietary DRM/codec build flags, balanced Dart syntax across `app/lib/`, valid GitHub Actions workflows, and presence of all 35 C++20 overlay modules.
- **Automated C++20 & E2E Security Test Suites (`daemon/tests/`, `engine/tests/`, `tools/tests/`):**
  Combines **17 C++20 daemon unit suites** (`daemon/tests/`) and **3 C++20 engine suites** (`engine/tests/`) with Python E2E and security tests (`tools/tests/`) that exercise the live compiled `prismd` binary across HTTP/SOCKS5 proxy relay tunneling, concurrent durability, snapshot tamper detection, proxy probing and search, bulk proxy parsing, engine manifest verification, loopback security fuzzing, profile metadata/diagnostics, and mobile companion contracts.

---

## Non-Negotiable Invariants & Verification Gates

| Invariant | Enforcement Mechanism | Verification Gate |
| --- | --- | --- |
| **Strict C++20 Hygiene** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2` (35 engine modules, 49 `prismd` components, 17 daemon + 3 engine C++20 suites) | `make -C engine/ffi all && make -C engine/tests test && make -C daemon test` |
| **Zero JS Injection / Zero Stock Faking** | Native C++20 overlay + 18-symbol C-ABI + SHA-256 `EngineRegistry` | `python3 tools/audit_repo_qa.py` + `prismd --self-test` |
| **Zero End-User Python Runtime** | Single native `prismd` binary + `libprism_engine` + Flutter | `ldd daemon/prismd` (only system libc/pthread/OpenSSL) |
| **Loopback Perimeter Security** | `127.0.0.1` bind + HTTP 403 `Host` & `Sec-Fetch-Site` checks | `tools/tests/test_prismd_security_fuzz.py` |
| **Patch & Corpus Integrity** | 355-patch verifier (180 Chromium M159 + 175 Gecko 159) + 90-capture schema validator | `tools/verify_patch_series.py` + `corpus/validate_corpus.py` |
| **Clean-Room Permissive Licensing** | Dual `MIT OR Apache-2.0`, zero copyleft/proprietary DRM, zero `app/web/` | `python3 tools/run_all_checks.py` |

---

## Related Documentation

- [`AGENTS.md`](../AGENTS.md) — Permanent engineering contract and non-negotiable rules
- [`docs/BUILD_GUIDE.md`](./BUILD_GUIDE.md) & [`docs/CROSS_PLATFORM_BUILD.md`](./CROSS_PLATFORM_BUILD.md) — Native C++20 and cross-platform CMake build instructions
- [`docs/PRISMD_API_REFERENCE.md`](./PRISMD_API_REFERENCE.md) — Loopback HTTP/1.1 Control Plane API (`/api/v1/*`)
- [`docs/MOBILE_ARCHITECTURE.md`](./MOBILE_ARCHITECTURE.md) — Android native container & iOS Companion architecture
- [`docs/REAL_DEVICE_FIDELITY_SPEC.md`](./REAL_DEVICE_FIDELITY_SPEC.md) — Hardware anchor & real-device capture schema
- [`docs/SECURITY_AND_COMPLIANCE.md`](./SECURITY_AND_COMPLIANCE.md) — Threat model, loopback perimeter, and clean-room gates
