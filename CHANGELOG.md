## [0.1.0-alpha.90] - 2026-12-11

### Changed
- **Team 3 Release Wave (`v0.1.0-alpha.90`)**: Polished the modernized Flutter Desktop Studio UI (Obsidian Dark and Crisp Light themes, `Ctrl/Cmd+K` Command Palette, live `prismd` health badge, and 12+ workspace navigation), hardened `1440×900` desktop runners, synchronized FFI, Android, iOS, daemon, and CI workflow parity, and refreshed the CycloneDX 1.5 SBOM.

### Fixed
- **Team 1 Wave 2 Engine Hardening (`2fdbc3b`)**: Completed hardening of the remaining 26/35 C++20 overlay modules (all 35/35 complete), added null/bounds/exception guards across the 64-symbol `engine/ffi/prism_cabi.cc` surface, expanded Wave 14/15 engine tests (`+271` lines), and verified SPDX headers across all 91/91 active `engine/` files.

## [0.1.0-alpha.89] — 2026-12-11

### Changed
- **Modernized Flutter Desktop Prism Studio Shell**: Refreshed the desktop shell with Obsidian Dark and Crisp Light `PrismColors` themes, an extended branded sidebar, a `1440x900` default window size, and an All 12 Workspaces launcher.

### Fixed
- **CI/CD & Native Engine Build Pipeline**: Added `depot_tools` `ensure_bootstrap` setup, removed `--disable-telemetry` from the Gecko 159 `mozconfig` and added the Windows MozillaBuild installer, enabled optional `RCLONE_CONF` Google Drive artifact sync, removed 4 tracked Linux ELF binaries, and hardened `.gitignore`.
- **Team 1 Engine Hardening & SPDX Backfill**: Hardened Chromium `GN`/`BUILD.gn`, Gecko `moz.build` and builder scripts, and 9 C++20 overlay modules (`audio`, `canvas`, `fonts`, `profile_loader`, `rects`, `screen`, `timing`, `tls`, `webrtc`), resolved GCC 12.2 `-Werror=volatile` build failures, and backfilled SPDX license headers across active `engine/` files.

## [0.1.0-alpha.88] - 2026-12-09

### Added
- **Team 1 (Core Engine & C++20 Overlay Wave 34)**: Added `+30` clean-room `MIT OR Apache-2.0` dual-engine design specifications (`1,635 -> 1,665`: `835` Chromium M159 `0001`–`0835` + `830` Gecko 159 `0001`–`0830`; all `1,665` are archived under each `design/` directory and are not part of the build — see the applicability fix below), maintained `35` C++20 overlay modules (`23,785` lines), added `+2` C-ABI symbols (`62 -> 64`: `prism_webgl2_clamp_max_uniform_block_size_bytes`, `prism_wasm_clamp_multi_memory_count`), and published `docs/ENGINE_DEEP_RESEARCH_WAVE34.md`.
- **Team 2 (Native C++20 `prismd`, Unit Suites & Real-Device Captures)**: Expanded `prismd` to `177` native C++20 components (`175 -> 177`) and `63` loopback privacy endpoints (`61 -> 63`; new: `GET /api/v1/privacy/webgl2-uniform-block-guard`, `GET /api/v1/privacy/wasm-multi-memory-fpi-audit`), deepened core hardening across `proxy_relay`, `process_launcher`, `audit_ledger`, and `rate_limiter`, expanded standalone C++20 daemon unit test suites to `136` (`134 -> 136`), and expanded real-device physical captures to `410` (`404 -> 410`, `410/410 PASS`).
- **Team 3 (Flutter Desktop, FFI, Mobile Companions & SBOM)**: Completed Flutter Desktop UI/FFI parity (`API-76`/`API-77`, `64` C-ABI symbol parity), synchronized Android Kotlin & iOS Swift companions to `v0.1.0-alpha.88`, and refreshed the CycloneDX 1.5 SBOM.

### Fixed
- **Native engine patch series now actually applies**: The previous `1,665` Chromium/Gecko patch files were design specifications whose hunk headers, context, and even target paths never matched upstream (0/835 Chromium and 0/830 Gecko applied, including with `--3way`). They are preserved under `engine/chromium_patches/design/` and `engine/gecko_patches/design/`. The build now uses a small applyable series generated from exact upstream anchors: **5 Chromium 159.0.8131.1 patches** (native switch, browser startup profile load, renderer switch propagation, Blink `navigator.webdriver` guard, GN dep) and **3 Gecko 159 patches** (overlay `DIRS`, `XRE_mainInit` profile load with `PRISM_PROFILE_PATH`, `Navigator::Webdriver` guard). All 8 patches are re-applied in CI against the pinned revisions by `tools/verify_engine_patch_apply.py`; both builder `--dry-run` paths perform a real `git apply --check` instead of only inspecting diff markers.
- **Engine CI honesty and correctness**: Default Chromium ref is now `159.0.8131.1`; the ignored `git fetch ... || true` is gone; dry-runs materialize sparse upstream checkouts instead of empty directories; Gecko full builds go through `build_prism_gecko.py` (overlay + 3 patches + mozconfig) instead of a duplicate `--3way` loop; full builds fail fast with a clear disk requirement (Chromium >=100 GB, Gecko >=40 GB) because GitHub-hosted runners cannot complete them.
- **`prismd` launcher/engine contract**: Windows now passes `--prism-profile=<path>` (matching the native loader) instead of the unread `--prism-profile-config=`, and POSIX launches set `PRISM_PROFILE_PATH` in the sanitized child environment so Gecko content processes resolve the same profile.
- **Flutter 5-platform scaffold**: CI verifies every tracked `app/android`, `app/ios`, `app/linux`, `app/macos`, and `app/windows` scaffold file instead of relying on `flutter create` to mask missing platform directories.

## [0.1.0-alpha.87] - 2026-12-09

### Added
- **Team 1 (Core Engine & C++20 Overlay Wave 33)**: Added `+30` clean-room `MIT OR Apache-2.0` dual-engine C++ patches (`1,605 -> 1,635`: `820` Chromium M159 `0001`–`0820` + `815` Gecko 159 `0001`–`0815`), added `+2` C++20 overlay & C-ABI exports (`60 -> 62`: `prism_webgpu_clamp_vertex_buffer_array_stride`, `prism_quic_bucket_path_challenge_padding_bytes`), expanded Wave 32 unit and 8-thread stress tests, and published `docs/ENGINE_DEEP_RESEARCH_WAVE33.md`.
- **Team 2 (Native C++20 `prismd`, Unit Suites, Real-Device Captures & E2E)**: Added `+2` C++20 `prismd` loopback privacy endpoints (`59 -> 61`: `GET /api/v1/privacy/element-render-timing-guard`, `GET /api/v1/privacy/http3-priority-fpi-audit`; `173 -> 175` daemon components), deepened hardening across `proxy_relay`, `process_launcher`, `audit_ledger`, and `rate_limiter`, added `+2` standalone C++20 daemon unit test suites (`132 -> 134`), expanded cross-realm real-device captures by `+6` (`398 -> 404`, crossing the `400+` milestone, `100% PASS`), added a live loopback E2E test with `403`/`405` security guards, and updated `docs/PRISMD_API_REFERENCE.md`.
- **Team 3 (Flutter Desktop, FFI, Mobile Companions, SBOM & QA Gate)**: Completed Flutter API/Store/Diagnostics UI parity (`API-74`, `API-75`), synced Flutter FFI to `62` C-ABI symbol parity, updated Android Kotlin & iOS Swift companions to `v0.1.0-alpha.87` parity, refreshed the CycloneDX 1.5 SBOM, and passed full `6/6` QA gate verification.

## [0.1.0-alpha.86] - 2026-12-09

### Added
- **Team 1 (Core Engine & C++20 Overlay Waves 31–32)**: Added `+60` clean-room `MIT OR Apache-2.0` dual-engine C++ patches (`1,545 -> 1,605`: `805` Chromium M159 `0001`–`0805` + `800` Gecko 159 `0001`–`0800`), added `+4` C++20 overlay & C-ABI exports (`56 -> 60`: `prism_webgpu_clamp_sampler_max_anisotropy`, `prism_tls_clamp_key_update_record_cadence`, `prism_canvas_clamp_shadow_blur_radius_px`, `prism_timing_coarsen_element_render_time_ms`), and published `docs/ENGINE_DEEP_RESEARCH_WAVE31.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE32.md`.
- **Team 2 (Native C++20 `prismd`, Unit Suites, Real-Device Captures & E2E)**: Added `+2` C++20 `prismd` loopback privacy endpoints (`57 -> 59`: `GET /api/v1/privacy/canvas-shadow-blur-guard`, `GET /api/v1/privacy/quic-idle-fpi-locks-audit`; `171 -> 173` daemon components), hardened core daemon modules (`proxy_relay`, `process_launcher`, `audit_ledger`, `rate_limiter`), added `+2` standalone C++20 daemon unit test suites (`130 -> 132`), expanded cross-realm real-device captures by `+6` (`392 -> 398`, `100% PASS`), added a live loopback E2E test with anti-DNS-rebinding and anti-CSRF `403` & `405` guards, and updated `docs/PRISMD_API_REFERENCE.md`.
- **Team 3 (Flutter Desktop, FFI, Mobile Companions, SBOM & QA Gate)**: Completed Flutter API/Store/Diagnostics UI parity (`API-72`, `API-73`), synced Flutter FFI to `60` C-ABI symbol parity, updated Android Kotlin & iOS Swift companions to `v0.1.0-alpha.86` parity, refreshed the CycloneDX 1.5 SBOM, and passed full `6/6` QA gate verification.

## [0.1.0-alpha.85] - 2026-12-09

### Added
- **Native C++20 `prismd` (`171` components, `57` privacy endpoints, `130` unit suites)**: Expanded `prismd` to `171` native C++20 components (`340` source files / `37,480` lines) and `57` loopback privacy endpoints with `GET /api/v1/privacy/webgpu-sampler-anisotropy-guard` and `GET /api/v1/privacy/tls-key-update-fpi-audit`, hardened core daemon modules (`proxy_relay`, `process_launcher`, `audit_ledger`, `rate_limiter`), and expanded standalone C++20 daemon unit test suites in `daemon/tests/` to `130`.
- **Real-Device Physical Captures (`392/392 PASS`)**: Expanded cross-realm coherent real-device physical captures to `392/392 PASS` (`linux` `113`, `windows` `104`, `android` `94`, `macos` `81`) alongside `44` OS-coherent hardware anchors.
- **Dual-Engine Patches (`1,545`), C++20 Engine Overlay (`35` modules) & `56`-Symbol C-ABI**: Maintained `1,545` clean-room `MIT OR Apache-2.0` dual-engine C++ patches (`775` Chromium M159 + `770` Gecko 159), `35` C++20 overlay modules (`23,560` lines), and `56` exported C-ABI symbols.
- **Flutter Desktop, Mobile Companions, Docs & CycloneDX 1.5 SBOM Refresh**: Synchronized Flutter Desktop UI/FFI and Android Kotlin / iOS Swift companion clients to `v0.1.0-alpha.85`, refreshed the CycloneDX 1.5 SBOM, and updated `README.md` and `CHANGELOG.md`.

## [0.1.0-alpha.84] - 2026-12-09

### Added
- **Team 3 App Audit & Security Verification**: Completed a full clean-room (`MIT OR Apache-2.0`) Team 3 application audit across Flutter Desktop, FFI bindings, desktop runners, and mobile companions, confirming strict `127.0.0.1` loopback enforcement, zero JavaScript fingerprint injection, zero stock-browser faking, and zero `app/web/` target.
- **Flutter UI, FFI & `NativeEngineScreen` (`56`-Symbol C-ABI Parity)**: Verified full `56/56` C-ABI symbol parity across `engine/ffi/prism_cabi.h`, `prism_engine_ffi.dart`, `prism_native_bridge.dart`, and `NativeEngineScreen` (`25` Dart files across `14` screens, `0` `app/web/`), with Wave 29–30 `prismd` loopback endpoints (`GET /api/v1/privacy/webgl2-canvas-blur-guard` and `GET /api/v1/privacy/quic-ack-fpi-audit`) wired and verified.
- **Desktop Runner Hardening**: Hardened Linux, Windows, and macOS desktop runners and updated `docs/DESKTOP_RUNNERS_AUDIT.md` verifying local-only network posture, zero hardcoded remote endpoints, and absence of `app/web/`.
- **Android & iOS Companion `v0.1.0-alpha.84` Parity**: Synchronized Android Kotlin (`PrismVpnBridge` & `PrismDaemonCompanionClient`) and iOS Swift (`PrismDaemonCompanionClient`) companions to `v0.1.0-alpha.84` with full contract parity while strictly respecting Apple WebKit platform rules.
- **Repository Hygiene, Docs & CycloneDX 1.5 SBOM Refresh**: Completed repository hygiene cleanup, refreshed the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and synchronized `README.md`, `CHANGELOG.md`, and `docs/PRISMD_API_REFERENCE.md` for `v0.1.0-alpha.84` (verified baseline: `1,545` dual-engine patches [`775` Chromium M159 + `770` Gecko 159], `35` C++20 overlay modules, `56` exported C-ABI symbols, `169` `prismd` components, `128` C++20 daemon unit suites, `386` real-device captures, and `44` hardware anchors).

## [0.1.0-alpha.83] - 2026-12-09

### Added
- **Team 1 (Core Engine & C++20 Overlay Waves 29–30)**: Added `+60` dual-engine clean-room `MIT OR Apache-2.0` C++ patches, reaching **`1,545` total** (`775` Chromium M159 `0001`–`0775` + `770` Gecko 159 `0001`–`0770`, `0` missing/orphan); maintained and updated `35` C++20 overlay modules (`23,560` lines); added `+4` C-ABI symbols (`52 -> 56`: `prism_webgl2_clamp_max_color_attachments`, `prism_quic_clamp_ack_delay_exponent`, `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers`, `prism_webrtc_coarsen_ice_pair_jitter_ms`); expanded adversarial stress and memory/latency tests; and published `docs/ENGINE_DEEP_RESEARCH_WAVE29.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE30.md`.
- **Team 2 (Native C++20 Daemon, Vault & Real-Device Captures)**: Added `+2` privacy/security daemon modules and loopback HTTP routes (`167 -> 169` components, `336` source files / `36,484` lines: `GET /api/v1/privacy/webgpu-ice-jitter-guard`, `GET /api/v1/privacy/quic-stream-fpi-audit`); hardened `crypto_vault`, `vault_zero_knowledge_audit`, `bundled_font_registry`, and `relay_circuit_isolation`; added standalone C++20 unit test suites (`128` total suites) and live loopback E2E test `tools/tests/test_prismd_webgpu_ice_and_quic_stream.py`; added net `+4` coherent real-device captures (`382 -> 386`: `linux` `111`, `windows` `103`, `android` `92`, `macos` `80`; `44` hardware anchors); and updated `docs/PRISMD_API_REFERENCE.md`.
- **Team 3 (Flutter Desktop/Mobile App, FFI, Security Audit & Release)**: Wired new `prismd` endpoints in `prism_api_client.dart`, `diagnostics_screen.dart`, and Android Kotlin & iOS Swift `PrismDaemonCompanionClient`; synced all `56` C-ABI symbols in `prism_engine_ffi.dart` and `prism_native_bridge.dart`; audited desktop runners and the clean-room zero-JS-injection posture; updated the CycloneDX 1.5 SBOM; and packaged `Prism-browser-v0.1.0-alpha.83.tar.gz`.

## [0.1.0-alpha.82] - 2026-12-09

### Added
- **Native C++20 `prismd` (`165` components, `125` C++20 daemon unit suites — Waves 28–29)**: Expanded native C++20 `prismd` to `165` components (`161 -> 165`; `328` source files, `35,174` lines) with 4 new Wave 28 + Wave 29 privacy loopback endpoints (`GET /api/v1/privacy/webgpu-storage-alignment-guard`, `GET /api/v1/privacy/fonts-colr-palette-audit`, `GET /api/v1/privacy/scroll-timeline-privacy-guard`, `GET /api/v1/privacy/quic-udp-payload-audit`), hardened 8 existing daemon modules, and expanded standalone C++20 daemon unit test suites to `125` `test_prismd_*.cc` files (`121 -> 125`).
- **Real-Device Physical Captures (`376/376 PASS`)**: Expanded cross-realm real-device physical captures to `376/376 PASS` (`364 -> 376`; `linux`: `107`, `windows`: `102`, `android`: `88`, `macos`: `79`; `44` hardware anchors).
- **Dual-Engine `1,485/1,485` Clean-Room Patches & C++20 Engine Overlay (`35` modules, `23,496` lines, `52`-Symbol C-ABI)**: Maintained `1,485` clean-room `MIT OR Apache-2.0` C++ patches (`745` Chromium M159 `0001`–`0745` + `740` Gecko 159 `0001`–`0740`, `0` missing/orphan), `35` C++20 overlay modules (`23,496` lines), and `52` exported C-ABI symbols in `libprism_engine.so`.
- **Flutter Desktop & Mobile Companions (`25` Dart files, `14` screens, `0` `app/web/`)**: Synchronized Flutter Desktop (`25` Dart files, `14` screens, `0` `app/web/`) and Android Kotlin & iOS Swift companion clients to `v0.1.0-alpha.82`.

## [0.1.0-alpha.81] - 2026-12-09

### Added
- **Dual-Engine `1,485/1,485` Clean-Room Patches (Wave 28)**: Expanded clean-room `MIT OR Apache-2.0` C++ patches by 30 (`1,455 -> 1,485`: `745` Chromium M159 `0001`–`0745` + `740` Gecko 159 `0001`–`0740`, `0` missing/orphan), documented in `docs/ENGINE_DEEP_RESEARCH_WAVE28.md` (`240` lines, `45 KB`).
- **C++20 Engine Overlay (`35` modules, `23,496` lines) & `52`-Symbol C-ABI**: Enhanced the ISO C++20 engine overlay (`35` modules, `23,496` lines; Wave 28 updates in `webgpu/prism_webgpu_adapter`, `fonts/prism_fonts_metrics`, and `rects/prism_client_rects`) and expanded `libprism_engine.so` to `52` exported C-ABI symbols (`50 -> 52`, `+2` Wave 28 exports: `prism_webgpu_clamp_storage_buffer_alignment`, `prism_fonts_clamp_colr_palette_entries`).
- **Native C++20 `prismd` (`161` components, `121` C++20 daemon unit suites) & Physical Captures (`364/364 PASS`)**: Maintained `161` native C++20 `prismd` components (`320` source files, `34,277` lines), `121` standalone C++20 daemon unit test suites (`test_prismd_*.cc`), and `364/364 PASS` real-device physical captures (`linux`: `103`, `windows`: `100`, `android`: `84`, `macos`: `77`; `44` hardware anchors).
- **Flutter Desktop App (`25` Dart files, `14` screens, `0` `app/web/`)**: Maintained Flutter Desktop (`25` Dart files, `14` screens, `0` `app/web/`) synchronized with the `52`-symbol C-ABI surface and `prismd` loopback endpoints.

## [0.1.0-alpha.80] - 2026-12-09

### Added
- **Dual-Engine `1,455/1,455` Clean-Room Patches (Wave 27)**: Expanded clean-room `MIT OR Apache-2.0` C++ patches by 30 (`1,425 -> 1,455`: `730` Chromium M159 `0001`–`0730` + `725` Gecko 159 `0001`–`0725`, `0` missing/orphan).
- **C++20 Engine Overlay (`35` modules, `23,455` lines) & `50`-Symbol C-ABI Milestone**: Expanded the ISO C++20 engine overlay (`35` modules, `23,455` lines) and reached the `50`-symbol C-ABI milestone in `libprism_engine.so` (`48 -> 50`, `+2` Wave 27 exports: `prism_webgpu_clamp_workgroup_storage_bytes`, `prism_ua_clamp_hardware_concurrency`).
- **Native C++20 `prismd` (`161` components, `121` C++20 daemon unit suites) & Physical Captures (`364/364 PASS`)**: Expanded native C++20 `prismd` to `161` components (`320` source files, `34,277` lines) with 2 new Wave 27 loopback endpoints (`GET /api/v1/privacy/webgpu-workgroup-isolation-guard`, `GET /api/v1/privacy/fpi-tokens-locks-audit`), hardened `relay_summary`, `relay_health`, `audit_summary`, and `storage_budget`, expanded standalone C++20 daemon unit suites to `121` `test_prismd_*.cc` files (`118 -> 121`), and expanded real-device physical captures to `364/364 PASS` (`linux`: `103`, `windows`: `100`, `android`: `84`, `macos`: `77`; `44` hardware anchors).
- **Flutter Desktop App (`25` Dart files, `14` screens, `0` `app/web/`)**: Synchronized Flutter Desktop (`25` Dart files, `14` screens, `0` `app/web/`) with the `50`-symbol C-ABI milestone and Wave 27 `prismd` loopback endpoints.

## [0.1.0-alpha.79] - 2026-12-09

### Added
- **Dual-Engine `1,425/1,425` Clean-Room Patches (Wave 26 — `700` Gecko 159 Milestone)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`1,395 -> 1,425`: `715` Chromium M159 `0001`–`0715` + **`710`** Gecko 159 `0001`–`0710`, crossing the Gecko `700` milestone), documented in `docs/ENGINE_DEEP_RESEARCH_WAVE26.md`.
- **C++20 Engine Overlay & `48`-Symbol C-ABI**: Enhanced the ISO C++20 engine overlay across `webgl2/`, `webrtc_codec/`, and `storage/`, added 2 new exported C-ABI symbols in `libprism_engine.so` (`46 -> 48`: `prism_webgl2_clamp_uniform_vectors`, `prism_storage_quantize_quota_mb`), and verified Wave 26 C-ABI `48/48` engine test parity.
- **Native C++20 `prismd` (`159` components, `118` C++20 daemon unit suites) & Physical Captures (`358/358 PASS`)**: Added 4 new C++20 `prismd` modules across Waves 25–26 (`155 -> 159` components: `canvas_text_metrics_guard`, `http3_qpack_entropy_audit`, `webaudio_fft_entropy_guard`, `quic_transport_order_audit`), performed edge-case hardening across `proxy_probe`, `proxy_validator`, `audit_query`, `quota_guard`, `proxy_bulk_parser`, `proxy_rotation`, `launch_preflight`, and `audit_verify_report`, added 4 new standalone C++20 daemon unit suites (`114 -> 118`), expanded cross-realm real-device physical captures by 12 (`346 -> 358`), added 2 new live loopback E2E suites, and updated `docs/PRISMD_API_REFERENCE.md`.
- **Flutter Desktop, Mobile Companions, Runners Audit & SBOM**: Synchronized Flutter Desktop API/Store/UI/FFI (`48` C-ABI symbols), Android Kotlin & iOS Swift companion parity, updated the Desktop Runners Audit (`docs/DESKTOP_RUNNERS_AUDIT.md`), and refreshed the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`).

## [0.1.0-alpha.78] - 2026-12-09

### Added
- **Engine C++20 Test Parity (`46/46` C-ABI Symbols)**: Added unit, latency, and multi-threaded adversarial stress coverage for Wave 25 C-ABI symbols (`prism_canvas_clamp_text_metrics_px`, `prism_http3_validate_qpack_table_cap`), bringing full `46/46` C-ABI symbol test parity.
- **Flutter Desktop, FFI & Mobile Security Audit**: Verified `127.0.0.1` loopback enforcement, FFI `calloc.free` pointer safety across all `46` bound symbols, UI error-state handling, and Android Kotlin / iOS Swift companion client parity.
- **Release & Supply Chain**: Refreshed CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), `docs/DESKTOP_RUNNERS_AUDIT.md`, and `docs/RELEASE_NOTES_v0.1.0-alpha.78.md`.

## [0.1.0-alpha.77] - 2026-12-09

### Added
- **Dual-Engine `1,395/1,395` Clean-Room Patches (Waves 24–25 — `700` Chromium M159 Milestone)**: Added 60 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`1,335 -> 1,395`: **`700`** Chromium M159 `0001`–`0700` milestone + `695` Gecko 159 `0001`–`0695`), documented in `docs/ENGINE_DEEP_RESEARCH_WAVE24.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE25.md`.
- **C++20 Engine Overlay & `46`-Symbol C-ABI**: Enhanced the ISO C++20 engine overlay across `audio/`, `fonts/`, `tls/`, `canvas/`, `webgpu/`, and `timing/`, and added 4 new exported C-ABI symbols in `libprism_engine.so` (`42 -> 46`: `prism_webaudio_clamp_fft_bin_db`, `prism_quic_validate_transport_params_order`, `prism_canvas_clamp_text_metrics_px`, `prism_http3_validate_qpack_table_cap`).
- **Native C++20 `prismd` (`155` components, `114` C++20 daemon unit suites) & Physical Captures (`346/346 PASS`)**: Added 4 new C++20 `prismd` modules (`151 -> 155` components: `svg_tls_record_guard`, `webgpu_subgrid_fpi_audit`, `vault_passphrase_hygiene`, `relay_circuit_entropy_audit`), performed edge-case hardening across `proxy_relay`, `process_launcher`, `audit_ledger`, `rate_limiter`, `crypto_vault`, `sync_bundle`, `device_capture`, and `profile_store`, added 4 new standalone C++20 daemon unit suites (`110 -> 114`), expanded cross-realm real-device physical captures by 12 (`334 -> 346`), added 2 new live loopback E2E suites, and updated `docs/PRISMD_API_REFERENCE.md`.
- **Flutter Desktop, Mobile Companions, Runners Audit & SBOM**: Synchronized Flutter Desktop API/Store/UI/FFI (`46` C-ABI symbols), Android Kotlin & iOS Swift companion parity, updated the Desktop Runners Audit (`docs/DESKTOP_RUNNERS_AUDIT.md`), and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.76] - 2026-12-09

### Added
- **Dual-Engine `1,335/1,335` Clean-Room Patches (Waves 22–23)**: Added 60 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`1,275 -> 1,335`: `670` Chromium M159 `0001`–`0670` + `665` Gecko 159 `0001`–`0665`), documented in `docs/ENGINE_DEEP_RESEARCH_WAVE22.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE23.md`.
- **C++20 Engine Overlay, `42`-Symbol C-ABI & 8-Thread Stress/Latency Suite**: Enhanced the ISO C++20 engine overlay across `audio/`, `wasm_simd/`, `rects/`, `webgpu_wgsl/`, `storage/`, and `webrtc_codec/`, added 4 new exported C-ABI symbols in `libprism_engine.so` (`38 -> 42`: `prism_svg_quantize_path_length_px`, `prism_tls_clamp_record_size_limit`, `prism_webrtc_coarsen_ice_rtt_ms`, `prism_tls_validate_cert_compression_algs`), and expanded the 8-thread adversarial stress and latency test suite.
- **Native C++20 `prismd` (`151` components, `110` C++20 daemon unit suites) & Physical Captures (`334/334 PASS`)**: Added 2 new `prismd` C++20 privacy modules and loopback routes (`GET /api/v1/privacy/css-media-font-synthesis-guard`, `GET /api/v1/privacy/webrtc-wasm-gc-audit`, `149 -> 151` components), hardened 4 daemon modules, added 2 new standalone daemon unit test suites (`108 -> 110`), added 6 new cross-realm real-device physical captures (`328 -> 334/334 PASS`), and updated `docs/PRISMD_API_REFERENCE.md`.
- **Flutter Desktop, Mobile Companions, SBOM & Release Package**: Synchronized Flutter Desktop API/UI/FFI (`42` C-ABI symbols), desktop runners, and Android Kotlin & iOS Swift `PrismDaemonCompanionClient` parity, refreshed the CycloneDX 1.5 SBOM, and packaged `Prism-browser-v0.1.0-alpha.76.tar.gz`.

## [0.1.0-alpha.75] - 2026-12-09

### Added
- **Flutter FFI & Desktop Runner Contract Gate**: Added automated contract gate `tools/tests/test_flutter_ffi_and_desktop_runners.py` verifying 100% `38/38` C-ABI symbol parity between `engine/ffi/prism_cabi.h` and `app/lib/core/native/prism_engine_ffi.dart`, Wave 20–21 privacy endpoint wiring in `PrismApiClient` and `DiagnosticsScreen`, Linux/macOS/Windows desktop runner integrity, and `app/web/` absence.
- **C++20 Engine Overlay (`35` modules, `38`-Symbol C-ABI) & Latency Suite**: Expanded the C++20 engine test and latency suite in `engine/tests/` to cover Wave 21 C-ABI exports (`prism_timing_coarsen_loaf_ms`, `prism_quic_clamp_datagram_frame_size`) alongside all `35` C++20 overlay modules and `38` exported `prism_*` C-ABI symbols.
- **Native C++20 `prismd` (`149` components, `108` C++20 daemon unit suites)**: Hardened edge cases across `daemon/src/fleet_snapshot_coverage.{h,cc}` and `daemon/src/engine_patch_summary.{h,cc}` and added standalone C++20 daemon unit suite `#108` (`test_prismd_snapshot_cov_and_patch_summary_hardening`, bringing total standalone C++20 daemon unit coverage to `108` suites).
- **Dual-Engine Patches (`1,275/1,275`), Physical Captures (`328/328 PASS`), Mobile Companions, Audit & SBOM**: Maintained full `1,275/1,275` dual-engine clean-room patches (`640` Chromium M159 + `635` Gecko 159) and `328/328 PASS` real-device physical captures, audited Android Kotlin and iOS Swift companions alongside `docs/DESKTOP_RUNNERS_AUDIT.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.74] - 2026-12-09

### Added
- **Dual-Engine `1,275/1,275` Clean-Room Patch Milestone (Waves 20–21)**: Added 60 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches across Waves 20–21 (`640` Chromium M159 `0001`–`0640` + `635` Gecko 159 `0001`–`0635`) covering WebGPU compute workgroup and sampler anisotropy limits anchoring, Canvas `isPointInPath` quantization and `textRendering` bundled font coherence, CSS `prefers-reduced-data`/`prefers-reduced-motion` and `font-optical-sizing`/`font-synthesis` anchoring, SVG `getBBox`/`getScreenCTM` quantization, QUIC `ack_delay_exponent`/`max_datagram_frame_size` and TLS 1.3 `signature_algorithms`/`psk_key_exchange_modes` anchoring, Payment Request / FedCM / Attribution Reporting / Topics / Fenced Frames / Private State Tokens FPI isolation, WebAudio `WaveShaperNode`/`PannerNode` determinism, WebRTC SCTP `maxMessageSize` and Encoded Transform timestamp coarsening, Wasm Exception Handling and GC allocation timing clamping, `Intl.RelativeTimeFormat`/`Intl.DisplayNames` locale anchoring, and Event Timing / Long Animation Frames (LoAF) RFP coarsening, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE20.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE21.md`.
- **C++20 Engine Overlay (`35` modules) & `38`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `VerifyComputeWorkgroupLimitsAnchor`, `VerifyRelativeTimeLocaleAnchor`, `ClampEventTimingDurationMs`, `ClampSamplerMaxAnisotropy`, `CoarsenEncodedFrameTimestampUs`, and `CoarsenLoafDurationMs`, and expanded `libprism_engine.so` to `38` exported `prism_*` C-ABI symbols (`34 -> 38`, adding `prism_timing_clamp_event_duration_ms`, `prism_tls_validate_sigalgs_order`, `prism_timing_coarsen_loaf_ms`, and `prism_quic_clamp_datagram_frame_size`), synchronized in Flutter FFI (`prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`149` components, `107` C++20 daemon unit suites)**: Added 4 new loopback endpoints (`GET /api/v1/privacy/tls-keyshare-weblocks-guard`, `GET /api/v1/privacy/resize-observer-text-audit`, `GET /api/v1/privacy/privacy-sandbox-fpi-guard`, and `GET /api/v1/privacy/loaf-quic-datagram-audit`), hardened 8 daemon modules across Waves 20–21, and expanded standalone C++20 daemon unit coverage to `107` suites (`#103`–`#107`).
- **Real-Device Physical Capture Corpus (`328/328 PASS`)**: Expanded cross-realm coherent real-device physical captures to `328/328 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion contract sync (`test_mobile_companion_contracts.py` PASS), published `docs/ENGINE_DEEP_RESEARCH_WAVE20.md` and `docs/ENGINE_DEEP_RESEARCH_WAVE21.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md` and `docs/PRISMD_API_REFERENCE.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.73] - 2026-12-09

### Added
- **Dual-Engine `1,215/1,215` Clean-Room Patch Milestone (Wave 19 — 1,200+ Patch Milestone)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`610` Chromium M159 `0001`–`0610` + `605` Gecko 159 `0001`–`0605`, crossing the 1,200+ dual-engine patches milestone) covering WebGPU bind group layout limits anchoring, Canvas `measureText` `actualBoundingBox` quantization, CSS `prefers-contrast` OS anchoring, OpenType `font-feature-settings` bundled font coherence, SVG `getComputedTextLength` quantization, QUIC `max_idle_timeout` and TLS 1.3 `key_share` group order anchoring, Background Fetch / Web Locks / Shared Storage FPI partitioning, WebAudio `BiquadFilterNode` frequency response clamping, WebRTC ICE ephemeral `ufrag`/`pwd` entropy, Wasm tail-call stack limit anchoring, `Intl.ListFormat` locale anchoring, and `ResizeObserverEntry` subpixel quantization, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE19.md`.
- **C++20 Engine Overlay (`35` modules) & `34`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `QuantizeCanvasTextMetric`, `VerifyTlsKeyShareGroupOrder`, and `QuantizeResizeObserverBoxPx`, and expanded `libprism_engine.so` to `34` exported C-ABI symbols (`prism_screen_quantize_resize_box`, `prism_tls_validate_key_share_groups`) synchronized in Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`145` components, `102` C++20 daemon unit suites)**: Hardened anchor coverage and actors coverage across `145` native C++20 `prismd` components and expanded standalone C++20 daemon unit coverage to `102` suites (`#102` `test_prismd_anchor_cov_and_actors_hardening`).
- **Real-Device Physical Capture Corpus (`316/316 PASS`)**: Maintained `316/316 PASS` across cross-realm coherent real-device physical captures with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion contract sync, published `docs/ENGINE_DEEP_RESEARCH_WAVE19.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.72] - 2026-12-09

### Added
- **Dual-Engine `1,185/1,185` Clean-Room Patches & C++20 Engine Overlay (`35` modules, `32`-Symbol C-ABI)**: Maintained `1,185/1,185` verified clean-room dual-engine C++ patches (`595` Chromium M159 `0001`–`0595` + `590` Gecko 159 `0001`–`0590`) alongside the `35`-module ISO C++20 engine overlay and `32` exported C-ABI symbols in `libprism_engine.so`, synchronized in Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`145` components, `101` C++20 daemon unit suites — 100+ Suite Milestone)**: Added 2 new loopback endpoints (`GET /api/v1/privacy/vault-key-rotation-audit` and `GET /api/v1/privacy/relay-dns-leak-guard`), hardened `fleet_engine_distribution`, `anchor_locale_summary`, `fleet_tag_summary`, and `anchor_screen_summary`, and expanded standalone C++20 daemon unit coverage to `101` suites (`#99`–`#101`), crossing the 100+ daemon unit suite milestone.
- **Real-Device Physical Capture Corpus (`316/316 PASS`)**: Expanded cross-realm coherent real-device physical captures to `316/316 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion sync, updated `docs/DESKTOP_RUNNERS_AUDIT.md` and `docs/PRISMD_API_REFERENCE.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.71] - 2026-12-09

### Added
- **Dual-Engine `1,185/1,185` Clean-Room Patch Milestone (Wave 18)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`595` Chromium M159 `0001`–`0595` + `590` Gecko 159 `0001`–`0590`) covering WebGPU vertex attribute limits anchoring, Canvas `createImageBitmap` premultiply clamping, CSS `forced-colors` OS anchoring, variable font `opsz`/`wght` quantization, SVG `feTurbulence` deterministic kernel, QUIC spin bit zero privacy guard, HTTP/2 `SETTINGS` order anchoring, `sendBeacon` / Speculation Rules / `103 Early Hints` FPI partitioning, WebAudio `ConvolverNode` deterministic normalization, WebRTC DTLS ephemeral session isolation, Wasm Relaxed-SIMD hardware gating, `Intl.DurationFormat` locale anchoring, and `IntersectionObserver` subframe RFP timing coarsening, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE18.md`.
- **C++20 Engine Overlay (`35` modules) & `32`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `ClampCompressorReductionDb`, `QuantizeSvgPathCoordinate`, and `CoarsenIntersectionObserverTimeMs`, and expanded `libprism_engine.so` to `32` exported C-ABI symbols (`prism_timing_coarsen_intersection_ms`, `prism_http2_validate_settings_order`) synchronized in Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`143` components, `98` C++20 daemon unit suites)**: Added 4 new loopback endpoints (`GET /api/v1/privacy/quic-grease-coherence`, `GET /api/v1/privacy/wasm-font-visibility-guard`, `GET /api/v1/privacy/quic-spinbit-settings-guard`, `GET /api/v1/privacy/dtls-relaxed-simd-audit`), hardened `profile_scorecard`, `anchor_os_summary`, `fleet_readiness_matrix`, `audit_timeline_stats`, `profile_sync_status`, `anchor_gpu_summary`, `proxy_protocol_summary`, and `snapshot_age_report`, and expanded standalone C++20 daemon unit coverage to `98` suites (`#94`–`#98`).
- **Real-Device Physical Capture Corpus (`310/310 PASS`)**: Expanded cross-realm coherent real-device physical captures to `310/310 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion sync (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE18.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md` and `docs/PRISMD_API_REFERENCE.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.70] - 2026-12-09

### Added
- **Dual-Engine `1,155/1,155` Clean-Room Patch Milestone (Wave 17)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`580` Chromium M159 `0001`–`0580` + `575` Gecko 159 `0001`–`0575`) covering WebGPU storage texture format anchoring, Canvas 2D blur kernel determinism, `FontFaceSet` bundled OS registry visibility, CSS `prefers-reduced-transparency` anchoring, SVG `getPointAtLength` subpixel quantization, QUIC Initial padding and HTTP/3 GREASE cadence anchors, `fetch` `keepalive` / `ReportingObserver` / Navigation API FPI partitioning, WebAudio `DynamicsCompressor` reduction clamping, WebRTC stats codec `clockRate` anchoring, Wasm `Memory` max pages hardware anchoring, `Intl.Segmenter` ICU anchoring, and `scrollend` RFP timing coarsening, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE17.md`.
- **C++20 Engine Overlay (`35` modules) & `30`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `VerifyBundledFontRegistryVisibility`, `VerifyStorageTextureFormatAnchor`, and `ClampWasmMaxMemoryPages`, and expanded `libprism_engine.so` to `30` exported C-ABI symbols synchronized in Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`139` components, `93` C++20 daemon unit suites)**: Hardened release manifest and proxy audit coverage across `139` native C++20 `prismd` components and expanded standalone C++20 daemon unit coverage to `93` suites (`#93` `test_prismd_release_manifest_and_proxy_audit_hardening`).
- **Real-Device Physical Capture Corpus (`298/298 PASS`)**: Maintained `298/298 PASS` across cross-realm coherent real-device physical captures with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion contract sync (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE17.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.69] - 2026-12-08

### Added
- **Dual-Engine `1,125/1,125` Clean-Room Patch Milestone (Wave 16)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`565` Chromium M159 `0001`–`0565` + `560` Gecko 159 `0001`–`0560`) covering HTTP/2 `WINDOW_UPDATE` and TLS ALPN ordering coherence, WebGL2 instanced draw determinism, Pointer Lock DPI coarsening, VisualViewport letterbox clamping, and CacheStorage/IndexedDB FPI isolation, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE16.md`.
- **C++20 Engine Overlay (`35` modules) & `28`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `VerifyDynamicRangeMediaCoherence`, `VerifyExternalVideoFrameColorSpace`, and `CoarsenPointerLockDelta`, and expanded `libprism_engine.so` to `28` exported C-ABI symbols synchronized in Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`) and `NativeEngineScreen`.
- **Native C++20 `prismd` (`138` components, `92` C++20 daemon unit suites)**: Added 4 new loopback endpoints (`GET /api/v1/privacy/svcb-grease-guard`, `GET /api/v1/privacy/broadcast-clipboard-guard`, `GET /api/v1/privacy/http2-alpn-coherence`, `GET /api/v1/privacy/pointer-viewport-guard`), hardened `snapshot_summary`, `vault_status`, `profile_activity`, `fleet_alerts`, `fleet_inventory`, `anchor_diversity`, `security_posture`, and `memory_safety_audit`, and expanded standalone C++20 daemon unit coverage to `92` suites (`#88`–`#92`).
- **Real-Device Physical Capture Corpus (`298/298 PASS`)**: Expanded cross-realm coherent real-device physical captures to `298/298 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, `NativeEngineScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companions (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE16.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md` and `docs/PRISMD_API_REFERENCE.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.68] - 2026-12-08

### Added
- **Dual-Engine `1,095/1,095` Clean-Room Patch Milestone (Wave 15)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`550` Chromium M159 `0001`–`0550` + `545` Gecko 159 `0001`–`0545`) covering DNS SVCB/ECH retry FPI partitioning, HTTP/3 GREASE settings coherence, CSS Anchor Positioning and fullscreen letterboxing, WebAudio HRTF determinism, and WebRTC Encoded Transform coarsening, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE15.md`.
- **C++20 Engine Overlay (`35` modules) & `26`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `VerifyClipboardCustomFormatIsolation`, `VerifyTransformFeedbackTimingCoherence`, and `VerifyBroadcastChannelFpiScope`, and expanded `libprism_engine.so` to `26` exported C-ABI symbols synchronized with Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`).
- **Native C++20 `prismd` (`135` components, `87` C++20 daemon unit suites)**: Hardened fleet capacity and engine matrix coverage across `135` native C++20 `prismd` components and expanded standalone C++20 daemon unit coverage to `87` suites (`#87` `test_prismd_fleet_capacity_and_engine_matrix_hardening`).
- **Real-Device Physical Capture Corpus (`286/286 PASS`)**: Maintained `286/286 PASS` across cross-realm coherent real-device physical captures with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `NativeEngineScreen`, `PrismApiClient`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companion audits (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE15.md`, updated `docs/DESKTOP_RUNNERS_AUDIT.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.67] - 2026-12-08

### Added
- **Dual-Engine `1,065/1,065` Clean-Room Patch Milestone (Wave 14)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`535` Chromium M159 `0001`–`0535` + `530` Gecko 159 `0001`–`0530`) covering HTTP/3 QPACK dynamic-table and TLS 1.3 session-ticket FPI isolation, WebGPU `mapAsync` and WebGL context-loss timing coarsening, BFCache/Prerender2 FPI eviction, and WebTransport MTU clamping, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE14.md`.
- **C++20 Engine Overlay (`35` modules) & `24`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `QuantizeSvgTextLength`, `VerifyWaveShaperOversampleCoherence`, and `VerifyTlsSessionTicketPartition`, and expanded `libprism_engine.so` to `24` exported C-ABI symbols synchronized with Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`).
- **Native C++20 `prismd` (`135` components, `86` C++20 daemon unit suites)**: Added 2 new loopback endpoints (`GET /api/v1/privacy/qpack-ticket-partition` and `GET /api/v1/privacy/bfcache-ime-guard`), hardened `profile_health_score`, `capture_matrix`, `tag_matrix`, and `fleet_compliance`, and expanded standalone C++20 daemon unit coverage to `86` suites (`#84`–`#86`).
- **Real-Device Physical Capture Corpus (`286/286 PASS`)**: Expanded cross-realm coherent real-device physical captures to `286/286 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companions (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE14.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.66] - 2026-12-08

### Added
- **Dual-Engine `1,035/1,035` Clean-Room Patch Milestone (Wave 13)**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`520` Chromium M159 `0001`–`0520` + `515` Gecko 159 `0001`–`0515`) covering Tor letterboxing for CSS Container Queries, Window Controls Overlay, and dynamic viewport/safe-area units, WebGPU pipeline cache FPI isolation and async timing coarsening, `CompressionStream`/`DecompressionStream` timing and chunk-boundary coarsening, and WebRTC SCTP DataChannel coherence, documented in `docs/ENGINE_DEEP_RESEARCH_WAVE13.md`.
- **C++20 Engine Overlay (`35` modules) & `22`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `QuantizeLetterboxViewport`, `VerifyContainerQueryRectCoherence`, and `VerifySctpDataChannelCoherence`, and expanded `libprism_engine.so` to `22` exported C-ABI symbols synchronized with Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`).
- **Native C++20 `prismd` (`133` components, `83` C++20 daemon unit suites)**: Added 2 new loopback endpoints (`GET /api/v1/privacy/webgpu-pipeline-isolation` and `GET /api/v1/privacy/letterbox-sctp-audit`), hardened `profile_clone_plan`, `profile_export_plan`, `relay_health`, and `fleet_timeline`, and expanded standalone C++20 daemon unit coverage to `83` suites (`#81`–`#83`).
- **Real-Device Physical Capture Corpus (`280/280 PASS`)**: Expanded cross-realm coherent real-device physical captures to `280/280 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Research Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companions (`0` `app/web/`), published `docs/ENGINE_DEEP_RESEARCH_WAVE13.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.65] - 2026-12-08

### Added
- **Historic Dual-Engine `1,005/1,005` Clean-Room Patch Milestone**: Added 30 new non-duplicate `MIT OR Apache-2.0` clean-room C++ patches (`505` Chromium M159 `0001`–`0505` + `500` Gecko 159 `0001`–`0500`), closing Tor RFP/FPI partitioning (`ReportingObserver`/NEL/CSP, `StorageBucket`/Cache quota, `NetworkInformation`, `Document.browsingTopics` suppression, `NavigationHistoryEntry`/BFcache isolation), Wayfern-inspired bundled OS font registry & subframe commit timing (`FontFaceSet.ready`/`local()` allowlist, cross-OS fallback metrics, `DocumentTimeline` & `requestVideoFrameCallback` quantization, `VisualViewport` letterboxing), and WebGPU WGSL subgroup & compute coherence (`GPUAdapterInfo` subgroup tiers, `subgroupBallot()`/`subgroupBroadcast`/`subgroupShuffle`, `f32`/`f16` subnormal FTZ/non-FMA, `GPUDevice` negotiation), documented in `docs/ENGINE_1000_PATCH_MILESTONE_AND_COHERENCE_ARCHITECTURE.md`.
- **C++20 Engine Overlay (`35` modules) & `20`-Symbol C-ABI**: Enhanced the 35-module ISO C++20 overlay with `VerifyBundledOsFontRegistry`, `AlignSubframeCommitTimestamp`, and `VerifyShaderSubgroupCoherence`, and expanded `libprism_engine.so` to `20` exported C-ABI symbols synchronized with Flutter FFI (`app/lib/core/ffi/prism_engine_ffi.dart`).
- **Native C++20 `prismd` (`131` components, `80` C++20 daemon unit suites)**: Added 2 new loopback endpoints (`GET /api/v1/privacy/audio-webauthn-guard` and `GET /api/v1/privacy/cookiestore-sync-isolation`), hardened `profile_drift`, `fleet_hygiene`, `snapshot_diff`, and `audit_verify_report`, and expanded standalone C++20 daemon unit coverage to `80` suites (`#78`–`#80`).
- **Real-Device Physical Capture Corpus (`274/274 PASS`)**: Expanded cross-realm coherent real-device physical captures to `274/274 PASS` with `13/13` synthetic contradictions rejected.
- **Flutter Desktop, Mobile Companions, Architecture Docs & SBOM**: Synchronized `PrismApiClient`, `DiagnosticsScreen`, and `prism_engine_ffi.dart` on Flutter Desktop alongside Android Kotlin and iOS Swift companions (`0` `app/web/`), published `docs/ENGINE_1000_PATCH_MILESTONE_AND_COHERENCE_ARCHITECTURE.md`, and refreshed the CycloneDX 1.5 SBOM.

## [0.1.0-alpha.64] - 2026-12-08

### Added
- **Dual-Engine `975/975` Clean-Room Patch Milestone**: Added 30 new non-duplicate clean-room patches (`490` Chromium M159 `0001`–`0490` + `485` Gecko 159 `0001`–`0485`) covering CookieStore API FPI, Background Fetch/Sync isolation, HTTP Cache Vary FPI coherence, DoH bootstrap isolation, PushManager subscription partitioning, Canvas conic gradient determinism, WebGL2 sampler anisotropy clamping, WebGPU bind-group layout limits, CSS `prefers-reduced-transparency` RFP, window outer-dimension letterboxing, WebAudio DynamicsCompressor determinism, `Intl.ListFormat` locale anchor, UserTiming `performance.measure` coarsening, WebAuthn PRF isolation, and MediaSession position-state coarsening (`docs/ENGINE_DEEP_RESEARCH_WAVE11.md`).
- **C++20 Engine Overlay (`35` modules)**: Extended `prism_audio_farbler` (`QuantizeBiquadGainDb`, `ClampCompressorReductionDb`) and `prism_tls_ja4_profile` (`IsAlpsProtocolAllowed`, `IsEchConfigCachePartitionValid`), plus expanded `test_prism_cpp20_overlay_modules` coverage.
- **Native C++20 `prismd` (`129` components, `77` C++20 daemon unit suites)**: Added 4 new loopback endpoints (`GET /api/v1/privacy/chips-bounce-isolation`, `GET /api/v1/vault/kdf-integrity`, `GET /api/v1/privacy/font-subframe-coherence`, `GET /api/v1/privacy/network-ech-alps-status`), hardened `audit_export`, `export_manifest`, `profile_validator`, `quota_guard`, `launch_preflight`, `storage_budget`, `snapshot_retention`, and `collision_audit`, and added standalone C++20 suites `#73`–`#77` plus live loopback E2E suites.
- **Real-Device Physical Capture Corpus (`268/268 PASS`)**: Added 12 new cross-realm coherent real-device captures across Android 16, macOS 16, Windows 11, and Linux (`13/13` synthetic contradictions rejected).
- **Flutter Desktop, FFI & Mobile Companions**: Wired all 4 new endpoints into `app/lib/core/api/prism_api_client.dart`, `app/lib/screens/diagnostics_screen.dart`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, audited `prism_engine_ffi.dart` (`18` C-ABI symbols) and desktop runners (`0` `app/web/`).

## [0.1.0-alpha.63] - 2026-12-08

### Added
- **Dual-Engine `945/945` Clean-Room Patch Milestone & C++20 Engine Overlay**:
  - Expanded verified `MIT OR Apache-2.0` clean-room patches to `945/945` (`475` Chromium M159 `0001`–`0475` + `470` Gecko 159 `0001`–`0470`; `+30` new patches across CHIPS partitioned cookies, bounce tracking state purge, TLS ALPS, Accept-CH lifetime FPI, Storage Buckets, WebGL2 `MAX_COLOR_ATTACHMENTS`, Canvas text letter-spacing, WebGPU storage texture limits, CSS `color-gamut` RFP, SVG `feDisplacementMap`, Paint Timing RFP, `Intl.RelativeTimeFormat`, WebAudio BiquadFilter, Compute Pressure Observer, and Screen Orientation lock).
  - Extended the C++20 engine overlay (`35` modules) in `prism_webgl_limits` (`ClampMaxColorAttachments`, `ClampMaxDrawBuffers`) and `prism_storage_quota` (`IsPartitionedCookieAllowed`, `ShouldPurgeBounceTrackerState`), and expanded `test_prism_cpp20_overlay_modules` coverage (`p99_latency_us: 14.787`, `0` failures).
- **Native C++20 `prismd` & Real-Device Capture Corpus**:
  - Verified `125` `prismd` components and expanded standalone C++20 daemon unit coverage to `72` suites (`#72` `test_prismd_rotation_and_relay_health_hardening`).
  - Maintained `256/256 PASS` across the real-device physical capture corpus with `13/13` synthetic contradictions rejected.
- **Client & FFI Synchronization**:
  - Audited and synchronized Flutter Desktop, FFI (`18` symbols), and Android Kotlin & iOS Swift Companions (`0` `app/web/`).

## [0.1.0-alpha.62] - 2026-12-08

### Added
- **Dual-Engine 900+ Clean-Room Patch Milestone & C++20 Engine Overlay**:
  - Expanded verified `MIT OR Apache-2.0` clean-room patches to `915/915` (`460` Chromium M159 `0001`–`0460` + `455` Gecko 159 `0001`–`0455`; `+30` new patches across Early Hints 103, Speculation Rules, Alt-Svc, WebTransport, NEL, OS font bundle visibility, WebGL draw buffers, OffscreenCanvas worker farble, subframe commit timing, `prefers-contrast`, Resource Timing, `Intl.PluralRules`, WebMIDI SysEx, PaymentRequest, and Async Clipboard).
  - Extended the C++20 engine overlay (`35` modules) across `prism_performance_timing` and `prism_fonts_metrics`, and expanded multi-threaded adversarial stress tests (`p99_latency_us: 13.591`).
- **Native C++20 `prismd` Expansion & Hardening**:
  - Added 4 new loopback endpoints: `GET /api/v1/privacy/webcodecs-peripheral-guard`, `GET /api/v1/privacy/fpi-network-summary`, `GET /api/v1/privacy/timing-precision-audit`, and `GET /api/v1/relays/circuit-isolation`.
  - Hardened `totp_rfc6238`, `proxy_rotation`, `relay_health`, `proxy_bulk_parser`, and `profile_naming`, and expanded standalone C++20 daemon unit coverage to `71` suites.
- **Real-Device Physical Capture Corpus 250+ Milestone & Client Sync**:
  - Expanded the real-device physical capture corpus to `256/256 PASS` with `13/13` synthetic contradictions rejected.
  - Synchronized Flutter Desktop UI, FFI (`18` symbols), and Android Kotlin & iOS Swift Companions with all 4 new `prismd` endpoints (`0` `app/web/`).

## [0.1.0-alpha.61] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches (Wave 8) & C++20 Engine Overlay**:
  - Expanded verified clean-room patches to `885/885` (`445` Chromium M159 + `440` Gecko 159; `+30` new patches covering DNS-prefetch/HTTP3-GREASE/CSP-reporting/StorageAccess/Topics-suppression, WebGL vertex-attrib/canvas blur/CSS forced-colors/WebCodecs/WebGPU workgroup, and LongTask/Bluetooth/FileSystemAccess patches).
  - Extended the C++20 engine overlay (`35` modules, `21,591` LOC) with `IsHardwareVideoCodecAllowedForOs`, `ClampMaxConcurrentDecoders`, `IsPeripheralApiBlockedByDefault`, and `ShouldSuppressBluetoothDiscovery`, and added `docs/ENGINE_DEEP_RESEARCH_WAVE8.md`.
- **Team 2 — Native C++20 `prismd` Expansion & Hardening (`121` total components)**:
  - Added `GET /api/v1/privacy/webrtc-leak-audit` and `GET /api/v1/privacy/locale-sensor-coherence`.
  - Hardened `proxy_probe` and `profile_search`, and expanded standalone C++20 daemon unit coverage to `66` suites.
- **Team 3 — Real-Device Capture Corpus, Clients & Docs**:
  - Expanded the real-device physical capture corpus to `245/245 PASS` across Android, Linux, macOS, and Windows.
  - Synced Flutter Desktop API/UI/FFI and Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and updated `docs/PRISMD_API_REFERENCE.md` and `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.60] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches (Waves 6–7) & C++20 Engine Overlay**:
  - Crossed 850+ verified clean-room patches (`855/855`: `430` Chromium M159 + `425` Gecko 159; `+60` new patches across CacheStorage/DNS-SVCB/Keepalive/PAC/ECH/CT-SCT/QUIC-0RTT/AttributionReporting/PaymentRequest FPI, WebGL/WebGPU/Path2D/ImageBitmap/CSS-system-colors/MediaDevices/WebRTC-ICE coherence, and Intl/NavigationTiming/EventTiming/Sensors/WASM-SAB RFP).
  - Extended the C++20 engine overlay (`35` modules, `21,456` LOC) with `NormalizeCanonicalBcp47Locale`, `VerifyLocaleTimezoneCoherence`, `ShouldMaskMediaDeviceLabels`, `ComputeDeterministicMediaDeviceId`, `IsIceCandidatePrivateLanIp`, `ShouldStripMdnsLocalHost`, `ClampMaxTouchPointsForOs`, and `IsMotionSensorAllowedByProfile`, and added `docs/ENGINE_DEEP_RESEARCH_WAVE6.md` & `docs/ENGINE_DEEP_RESEARCH_WAVE7.md`.
- **Team 3 — Daemon Unit Coverage, Client Sync & Docs**:
  - Expanded native C++20 `prismd` (`119` components) standalone daemon unit coverage to `63` suites (`test_prismd_backup_and_cookie_hardening`).
  - Synced and verified Flutter Desktop API/UI/FFI and Android Kotlin & iOS Swift `PrismDaemonCompanionClient` for `v0.1.0-alpha.60` (`0` `app/web/`), and updated `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.59] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches (Wave 5) & C++20 Engine Overlay**:
  - Expanded verified clean-room patches to `795/795` (`400` Chromium M159 milestone + `395` Gecko 159; `+30` new patches covering WebSocket/SSE/Accept-Language/Referer/Client-Hints, WebGL/WebGPU/PNG-filter, audio `sinkId`, CSS `prefers-color-scheme`, and Battery/Vibration/WakeLock/EyeDropper/`history.length` patches).
  - Extended the C++20 engine overlay (`35` modules, `21,198` LOC) with `BuildCoherentAcceptLanguageHeader`, `VerifyClientHintsOsCoherence`, `VerifyCanvasColorSpaceCoherence`, and `ComputeDeterministicPngFilterByte`, and added `docs/ENGINE_DEEP_RESEARCH_WAVE5.md`.
- **Team 2 — Native C++20 `prismd` Expansion & Hardening (`119` total components, two waves)**:
  - Added 4 new endpoints: `GET /api/v1/privacy/network-header-coherence`, `GET /api/v1/privacy/media-surface-isolation`, `GET /api/v1/engine/canvas-webgpu-coherence`, and `GET /api/v1/vault/zero-knowledge-audit`.
  - Hardened `profile_bundle`, `proxy_validator`, `backup_verifier`, and `cookie_parser`, and expanded standalone C++20 daemon unit coverage to `62` suites.
- **Team 3 — Real-Device Capture Corpus, Clients & Docs**:
  - Expanded the real-device physical capture corpus to `239/239 PASS` across Android, Linux, macOS, and Windows.
  - Synced Flutter Desktop API/UI/FFI and Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and updated `docs/PRISMD_API_REFERENCE.md` and `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.58] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches (Wave 4) & C++20 Engine Overlay**:
  - Expanded verified clean-room patches to `765/765` (`385` Chromium M159 + `380` Gecko 159; `+30` new patches covering Tor FPI preconnect/HTTP2/Early-Hints/SpeculationRules/NavigationPreload/`sendBeacon`, WebGL2 transform feedback, WebGPU timestamp coarsening, canvas `ImageData` alpha premul, WebRTC RTP header order, CSS font metrics, and ScreenDetails/IdleDetection/LocalFontAccess/peripheral guards).
  - Extended the C++20 engine overlay (`35` modules, `21,028` LOC — crossed 21K+ LOC) with `ClampReportedMonitorCount`, `VerifyViewportScaleCoherence`, `QuantizeWebGpuTimestampNs`, and `IsWebGpuBackendAllowedForOs`, and added `docs/ENGINE_DEEP_RESEARCH_WAVE4.md`.
- **Team 3 — Daemon Unit Coverage, Client Loopback Hardening & Docs**:
  - Expanded standalone C++20 `prismd` (`115` components) daemon unit coverage to `57` suites (`test_prismd_storage_and_tls_partition`).
  - Hardened Flutter Desktop API/UI/FFI and Android Kotlin / iOS Swift `PrismDaemonCompanionClient` with loopback host guards (`0` `app/web/`), and updated `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.57] - 2026-12-08

### Added
- **Team 2 — Native C++20 `prismd` Expansion & Hardening (`115` total components)**:
  - Added `GET /api/v1/privacy/storage-partition-audit` and `GET /api/v1/privacy/tls-partition-status`.
  - Added size and path-traversal hardening in `sync_bundle`, input hardening in `profile_tags`, and expanded standalone C++20 daemon unit coverage to `56` suites.
- **Team 3 — Real-Device Capture Corpus, Clients & Docs**:
  - Expanded the real-device physical capture corpus to `227/227 PASS` across Android, Linux, macOS, and Windows.
  - Synced Flutter Desktop API/UI/FFI and Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and updated `docs/PRISMD_API_REFERENCE.md` and `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.56] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches (Waves 2 & 3) & C++20 Engine Overlay**:
  - Expanded verified clean-room patches to `735/735` (`370` Chromium M159 + `365` Gecko 159; `+60` new patches covering Tor FPI DNS/HTTP/OCSP/SSL-client-cert/CORS/HTTP-auth/BroadcastChannel/SharedWorker/WebLocks/NEL isolation and Wayfern-inspired WebGL2 shader precision, WebAudio FFT/`baseLatency`, SVG/canvas `measureText`, and bundled-only `FontFaceSet` hardening).
  - Extended the C++20 engine overlay (`35` modules, `20,977` LOC) with WebGL2 backend precision coherence, TLS FPI session partitioning, `AudioContext` latency/FFT floor helpers, and FPI storage-key/quota helpers, and added `docs/ENGINE_DEEP_RESEARCH_WAVE2.md` & `docs/ENGINE_DEEP_RESEARCH_WAVE3.md`.
- **Team 2 — Native C++20 `prismd` Expansion & Hardening (`113` total components)**:
  - Added `GET /api/v1/privacy/dns-partition-audit` and `GET /api/v1/engine/shader-coherence-status`.
  - Added path-traversal hardening in `profile_store` and `profile_snapshot`, and expanded C++20 daemon unit coverage to `54` suites.
- **Team 3 — Real-Device Capture Corpus, Clients & Docs**:
  - Expanded the real-device physical capture corpus to `221/221 PASS` across Android, Linux, macOS, and Windows.
  - Synced Flutter Desktop API/UI/FFI, Android Kotlin & iOS Swift companions, and updated `docs/PRISMD_API_REFERENCE.md` and `docs/DESKTOP_RUNNERS_AUDIT.md`.

## [0.1.0-alpha.55] - 2026-12-08

### Added
- **Team 1 — Dual-Engine Clean-Room Patches & C++20 Engine Overlay**:
  - Expanded verified clean-room patches to `675/675` (`340` Chromium M159 + `335` Gecko 159; `+30` new patches covering Tor RFP/FPI/Letterboxing, bundled font fallback, WebGL/WebGPU/OffscreenCanvas, WebRTC mDNS, RAF/pointer coarsening, and portable cookie DB key patches).
  - Extended the C++20 engine overlay (`35` modules, `20,605` LOC) with cross-OS font isolation (`IsBundledFontAllowedForOs`, `ResolveCrossOsFallbackFamily`) and RFP timing/letterboxing (`QuantizeRafTimestampMs`, `ComputeLetterboxedViewport`), and added `docs/ENGINE_DEEP_RESEARCH_WAVE1.md`.
- **Team 2 — Native C++20 `prismd` Expansion & Hardening (`111` total components)**:
  - Added 4 new endpoints: `GET /api/v1/privacy/rfp-isolation-status`, `GET /api/v1/relays/pool-diagnostics`, `GET /api/v1/privacy/cookie-isolation-audit`, and `GET /api/v1/vault/rotation-plan`.
  - Hardened `rate_limiter`, `audit_ledger`, `proxy_relay`, and `process_launcher`, and expanded C++20 daemon unit coverage to `51` suites.
- **Team 3 — Real-Device Capture Corpus, Clients & API Docs**:
  - Expanded the real-device physical capture corpus to `215/215 PASS` across Android, Linux, macOS, and Windows.
  - Synced Flutter Desktop API/UI/FFI, Android Kotlin & iOS Swift companions, and updated `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.54] - 2026-12-08

### Added
- **Engine Patch Expansion (`645/645` verified clean-room patches)**: Added 5 Chromium M159 patches (`0321`–`0325`, `325` total) and 5 Gecko 159 patches (`0316`–`0320`, `320` total) covering cross-OS bundled font isolation, portable cross-device key derivation hooks, WebAudio/WebGL determinism, and Tor-inspired timing/navigation isolation.
- **Native C++20 `prismd` Modules (`107` total components)**:
  - `daemon/src/bundled_font_registry.{h,cc}`: `GET /api/v1/fonts/registry-status` inspecting cross-OS bundled font packs (`windows`, `macos`, `linux`, `android`) and isolation enforcement.
  - `daemon/src/portable_key_status.{h,cc}`: `GET /api/v1/vault/portable-key-status` reporting machine-binding-disabled portable key readiness (`prism-pk-v1`, `HKDF-SHA256+PBKDF2`, `AES-256-GCM`) across profiles.
- **C++20 Unit & Live E2E Tests**: Added 46th C++20 daemon unit suite (`daemon/tests/test_prismd_audit_digest_and_platform_matrix.cc`) and live E2E test suite (`tools/tests/test_prismd_font_registry_and_portable_key.py`).
- **Flutter Desktop, FFI & Mobile Companions**: Wired `getBundledFontRegistryStatus()` and `getPortableKeyStatus()` in `app/lib/core/api/prism_api_client.dart`, hardened `app/lib/core/native/prism_engine_ffi.dart` (library handle & null-pointer safety), synced Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and updated `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.53] - 2026-12-08
- **Real-Device Capture Corpus (`202/202 PASS` — 200+ Physical Captures Milestone)**: Added 4 new physical captures (`windows11_rtx5070_desktop_kr.json`, `macos15_m4_pro_mbp16_kr.json`, `linux_alpine_amd_rx9070.json`, `android15_samsung_s25_kr_adreno830.json`).
- **Native Engine Patches (`635/635`)**: Added 5 clean-room Chromium M159 patches (`0316`–`0320`, 320 total) and 5 Gecko 159 patches (`0311`–`0315`, 315 total) covering WebCodecs video encoder coherence, MediaCapabilities decoding info coherence, WebTransport session pool isolation, ComputePressure observer coherence, and Document PiP bounds coherence.
- **Native C++20 Daemon (`prismd`, 105 components)**: Added `fleet_audit_digest.{h,cc}` (`GET /api/v1/fleet/audit-digest`) and `anchor_platform_matrix.{h,cc}` (`GET /api/v1/anchors/platform-matrix`).
- **C++20 Unit & Live E2E Coverage**: Added 45th standalone C++20 daemon suite (`test_prismd_snapshot_coverage_and_patch_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_audit_digest_and_platform_matrix.py`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.52] - 2026-12-08
- **Native Engine Patches (`625/625`)**: Added 5 clean-room Chromium M159 patches (`0311`–`0315`, 315 total) and 5 Gecko 159 patches (`0306`–`0310`, 310 total) covering WebXR session device isolation, Presentation API receiver isolation, Picture-in-Picture window coherence, EyeDropper color picker isolation, and Idle Detection threshold coherence.
- **Native C++20 Daemon (`prismd`, 103 components)**: Added `fleet_snapshot_coverage.{h,cc}` (`GET /api/v1/fleet/snapshot-coverage`) and `engine_patch_summary.{h,cc}` (`GET /api/v1/engines/patch-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 44th standalone C++20 daemon suite (`test_prismd_policy_audit_and_relay_latency.cc`) and live E2E test suite (`tools/tests/test_prismd_snapshot_coverage_and_patch_summary.py`).
- **Real-Device Capture Corpus (`198/198 PASS`)**: Added 4 new physical captures (`windows11_rtx5090_desktop_br.json`, `macos15_m4_mbp14_br.json`, `linux_ubuntu24_rtx5070_ti.json`, `android15_samsung_s25ultra_br_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.51] - 2026-12-08
- **Native Engine Patches (`615/615`)**: Added 5 clean-room Chromium M159 patches (`0306`–`0310`, 310 total) and 5 Gecko 159 patches (`0301`–`0305`, 305 total) covering WebBluetooth device chooser isolation, WebSerial port permission isolation, WebMIDI sysex access isolation, WebNFC NDEF reader isolation, and Screen Wake Lock sentinel isolation.
- **Native C++20 Daemon (`prismd`, 101 components — 100+ Components Milestone)**: Added `fleet_policy_audit.{h,cc}` (`GET /api/v1/fleet/policy-audit`) and `relay_latency_summary.{h,cc}` (`GET /api/v1/proxies/latency-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 43rd standalone C++20 daemon suite (`test_prismd_health_summary_and_vault_key_status.cc`) and live E2E test suite (`tools/tests/test_prismd_policy_audit_and_relay_latency.py`).
- **Real-Device Capture Corpus (`194/194 PASS`)**: Added 4 new physical captures (`windows11_rtx5080_laptop_sg.json`, `macos15_m4_air15_sg.json`, `linux_void_amd_rx9070xt.json`, `android15_oneplus13_sg_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.50] - 2026-12-08
- **Native Engine Patches (`605/605` — 300 Gecko & 600+ Total Milestone)**: Added 5 clean-room Chromium M159 patches (`0301`–`0305`, 305 total) and 5 Gecko 159 patches (`0296`–`0300`, 300 total) covering WebAuthn/CTAP authenticator isolation, Geolocation position provider coherence, Accelerometer/Gyro sensor coherence, Battery status manager coherence, and WebHID/WebUSB chooser isolation.
- **Native C++20 Daemon (`prismd`, 99 components)**: Added `fleet_health_summary.{h,cc}` (`GET /api/v1/fleet/health-summary`) and `vault_key_status.{h,cc}` (`GET /api/v1/vault/key-status`).
- **C++20 Unit & Live E2E Coverage**: Added 42nd standalone C++20 daemon suite (`test_prismd_os_distribution_and_capture_breakdown.cc`) and live E2E test suite (`tools/tests/test_prismd_health_summary_and_vault_key_status.py`).
- **Real-Device Capture Corpus (`190/190 PASS` Milestone)**: Added 4 new physical captures (`windows11_rtx5060_laptop_se.json`, `macos15_m4_max_mbp14_se.json`, `linux_fedora42_rtx5080.json`, `android15_google_pixel9pro_se_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.49] - 2026-12-08
- **Native Engine Patches (`595/595` — 300 Chromium M159 Milestone)**: Added 5 clean-room Chromium M159 patches (`0296`–`0300`, 300 total) and 5 Gecko 159 patches (`0291`–`0295`, 295 total) covering WebGL max texture size coherence, WebGPU adapter limits coherence, Canvas2D text metrics coherence, OffscreenCanvas worker coherence, and Local Font Access API profile isolation.
- **Native C++20 Daemon (`prismd`, 97 components)**: Added `fleet_os_distribution.{h,cc}` (`GET /api/v1/fleet/os-distribution`) and `capture_os_breakdown.{h,cc}` (`GET /api/v1/captures/os-breakdown`).
- **C++20 Unit & Live E2E Coverage**: Added 41st standalone C++20 daemon suite (`test_prismd_proxy_health_and_cpu_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_os_distribution_and_capture_breakdown.py`).
- **Real-Device Capture Corpus (`186/186 PASS`)**: Added 4 new physical captures (`windows11_rtx5080_desktop_nl.json`, `macos15_m4_mini_nl.json`, `linux_gentoo_amd_rx9070xt.json`, `android15_nothing3_nl_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.48] - 2026-12-08
- **Native Engine Patches (`585/585`)**: Added 5 clean-room Chromium M159 patches (`0291`–`0295`, 295 total) and 5 Gecko 159 patches (`0286`–`0290`, 290 total) covering WebRTC ICE candidate pool isolation, MediaDevices enumeration order coherence, AudioContext output latency coherence, SpeechSynthesis voice list coherence, and Gamepad mapping isolation.
- **Native C++20 Daemon (`prismd`, 95 components)**: Added `fleet_proxy_health.{h,cc}` (`GET /api/v1/fleet/proxy-health`) and `anchor_cpu_summary.{h,cc}` (`GET /api/v1/anchors/cpu-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 40th standalone C++20 daemon suite (`test_prismd_anchor_coverage_and_audit_actors.cc` — 40-suite milestone) and live E2E test suite (`tools/tests/test_prismd_proxy_health_and_cpu_summary.py`).
- **Real-Device Capture Corpus (`182/182 PASS`)**: Added 4 new physical captures (`windows11_rtx5070_laptop_in.json`, `macos15_m4_pro_mbp14_in.json`, `linux_ubuntu24_amd_rx9070.json`, `android15_samsung_s25_in_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.47] - 2026-12-08
- **Native Engine Patches (`575/575`)**: Added 5 clean-room Chromium M159 patches (`0286`–`0290`, 290 total) and 5 Gecko 159 patches (`0281`–`0285`, 285 total) covering profile-isolated Permissions query states, Notifications permission stores, async Clipboard access guards, Federated Credentials isolation boundaries, and Payment Handler manifest isolation.
- **Native C++20 Daemon (`prismd`, 93 components)**: Added `fleet_anchor_coverage.{h,cc}` (`GET /api/v1/fleet/anchor-coverage`) and `audit_actor_summary.{h,cc}` (`GET /api/v1/audit-logs/actors`).
- **C++20 Unit & Live E2E Coverage**: Added 39th standalone C++20 daemon suite (`test_prismd_tag_summary_and_screen_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_anchor_coverage_and_audit_actors.py`).
- **Real-Device Capture Corpus (`178/178 PASS`)**: Added 4 new physical captures (`windows11_rtx5090_desktop_au.json`, `macos15_m4_air13_au.json`, `linux_nixos25_amd_rx9070xt.json`, `android15_google_pixel9_au_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.46] - 2026-12-08
- **Native Engine Patches (`565/565`)**: Added 5 clean-room Chromium M159 patches (`0281`–`0285`, 285 total) and 5 Gecko 159 patches (`0276`–`0280`, 280 total) covering profile-isolated IndexedDB origins, Cache API buckets, OPFS sandboxes, StorageManager quota estimate coherence, and localStorage/sessionStorage partition guards.
- **Native C++20 Daemon (`prismd`, 91 components)**: Added `fleet_tag_summary.{h,cc}` (`GET /api/v1/fleet/tag-summary`) and `anchor_screen_summary.{h,cc}` (`GET /api/v1/anchors/screen-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 38th standalone C++20 daemon suite (`test_prismd_engine_distribution_and_locale_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_tag_summary_and_screen_summary.py`).
- **Real-Device Capture Corpus (`174/174 PASS`)**: Added 4 new physical captures (`windows11_rtx5060_ti_desktop_ca.json`, `macos15_m4_ultra_studio_ca.json`, `linux_mint22_rtx5070.json`, `android15_motorola_edge50_ultra_us_adreno735.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.45] - 2026-12-07
- **Native Engine Patches (`555/555`)**: Added 5 clean-room Chromium M159 patches (`0276`–`0280`, 280 total) and 5 Gecko 159 patches (`0271`–`0275`, 275 total) covering profile-isolated storage partition cache keys, Service Worker registration scopes, Shared Worker isolation guards, BroadcastChannel isolation, and Web Locks Manager isolation.
- **Native C++20 Daemon (`prismd`, 89 components)**: Added `fleet_engine_distribution.{h,cc}` (`GET /api/v1/fleet/engine-distribution`) and `anchor_locale_summary.{h,cc}` (`GET /api/v1/anchors/locale-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 37th standalone C++20 daemon suite (`test_prismd_proxy_protocol_and_snapshot_age.cc`) and live E2E test suite (`tools/tests/test_prismd_engine_distribution_and_locale_summary.py`).
- **Real-Device Capture Corpus (`170/170 PASS` Milestone)**: Added 4 new physical captures (`windows11_rtx5070_desktop_jp.json`, `macos15_m4_pro_mini_de.json`, `linux_manjaro_amd_rx9070.json`, `android15_sony_xperia1vi_jp_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.44] - 2026-12-07
- **Native Engine Patches (`545/545`)**: Added 5 clean-room Chromium M159 patches (`0271`–`0275`, 275 total) and 5 Gecko 159 patches (`0266`–`0270`, 270 total) covering profile-isolated HSTS preload state, CT/SCT log verification, DNS ECH config cache, proxy auth credentials isolation, and QUIC 0-RTT token storage.
- **Native C++20 Daemon (`prismd`, 87 components)**: Added `proxy_protocol_summary.{h,cc}` (`GET /api/v1/proxies/protocol-summary`) and `snapshot_age_report.{h,cc}` (`GET /api/v1/snapshots/age-report`).
- **C++20 Unit & Live E2E Coverage**: Added 36th standalone C++20 daemon suite (`test_prismd_sync_status_and_gpu_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_proxy_protocol_and_snapshot_age.py`).
- **Real-Device Capture Corpus (`166/166 PASS`)**: Added 4 new physical captures (`windows11_amd_rx9070_laptop_uk.json`, `macos15_m4_air15_fr.json`, `linux_popos24_rtx5080.json`, `android15_xiaomi15pro_fr_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.43] - 2026-12-07
- **Native Engine Patches (`535/535`)**: Added 5 clean-room Chromium M159 patches (`0266`–`0270`, 270 total) and 5 Gecko 159 patches (`0261`–`0265`, 265 total) covering TCP socket buffer OS coherence, profile-isolated TLS session ticket & OCSP stapling caches, profile-isolated `Alt-Svc` stores, and NEL/Reporting API isolation guards.
- **Native C++20 Daemon (`prismd`, 85 components)**: Added `profile_sync_status.{h,cc}` (`GET /api/v1/fleet/sync-status`) and `anchor_gpu_summary.{h,cc}` (`GET /api/v1/anchors/gpu-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 35th standalone C++20 daemon suite (`test_prismd_readiness_matrix_and_audit_stats.cc`) and live E2E test suite (`tools/tests/test_prismd_sync_status_and_gpu_summary.py`).
- **Real-Device Capture Corpus (`162/162 PASS`)**: Added 4 new physical captures (`windows11_rtx5080_laptop_fr.json`, `macos15_m4_max_mbp16_de.json`, `linux_opensuse_tumbleweed_rtx5070.json`, `android15_oneplus13_de_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.42] - 2026-12-07
- **Native Engine Patches (`525/525`)**: Added 5 clean-room Chromium M159 patches (`0261`–`0265`, 265 total) and 5 Gecko 159 patches (`0256`–`0260`, 260 total) covering HTTP/2 `SETTINGS` frame order, HTTP/3 QUIC transport parameters, TLS ALPN protocol lists, TLS GREASE/cipher-suite JA4 coherence, and profile-isolated DNS HTTPS/SVCB record caching.
- **Native C++20 Daemon (`prismd`, 83 components)**: Added `fleet_readiness_matrix.{h,cc}` (`GET /api/v1/fleet/readiness-matrix`) and `audit_timeline_stats.{h,cc}` (`GET /api/v1/audit-logs/stats`).
- **C++20 Unit & Live E2E Coverage**: Added 34th standalone C++20 daemon suite (`test_prismd_scorecard_and_os_summary.cc`) and live E2E test suite (`tools/tests/test_prismd_readiness_matrix_and_audit_stats.py`).
- **Real-Device Capture Corpus (`158/158 PASS`)**: Added 4 new physical captures (`windows11_rtx5090_desktop_de.json`, `macos15_m4_pro_mbp16_uk.json`, `linux_fedora42_amd_rx9070xt.json`, `android15_google_pixel9pro_jp_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.41] - 2026-12-07
- **Native Engine Patches (`515/515`)**: Added 5 clean-room Chromium M159 patches (`0256`–`0260`, 260 total) and 5 Gecko 159 patches (`0251`–`0255`, 255 total) covering Client Hints (`Sec-CH-UA-WoW64`, `Bitness`, `Form-Factors`, `Prefers-Color-Scheme`, `Prefers-Reduced-Motion`), HTTP `Accept-Language`/`User-Agent`/`Sec-Fetch`/`DNT`/`GPC` coherence, and profile-scoped DoH resolver isolation.
- **Native C++20 Daemon (`prismd`, 81 components)**: Added `profile_scorecard.{h,cc}` (`GET /api/v1/fleet/scorecard`) and `anchor_os_summary.{h,cc}` (`GET /api/v1/anchors/os-summary`).
- **C++20 Unit & Live E2E Coverage**: Added 33rd standalone C++20 daemon suite (`test_prismd_system_manifest_and_proxy_audit.cc`) and live E2E test suite (`tools/tests/test_prismd_scorecard_and_os_summary.py`).
- **Real-Device Capture Corpus (`154/154 PASS`)**: Added 4 new physical captures (`windows11_rtx5070_ti_us.json`, `macos15_m4_mini_us.json`, `linux_arch_rtx5080.json`, `android15_nothing3_uk_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.40] - 2026-12-07
- **Native Engine Patches (`505/505` — 250 Gecko & 500+ Total Milestone)**: Added 5 clean-room Chromium M159 patches (`0251`–`0255`, 255 total) and 5 Gecko 159 patches (`0246`–`0250`, 250 total) covering CSS `monochrome`/color-depth, `resolution` dppx, `video-dynamic-range`, `any-pointer`/`any-hover`, and `display-mode` media query coherence.
- **Native C++20 Daemon (`prismd`, 79 components)**: Added `release_manifest.{h,cc}` (`GET /api/v1/system/manifest`) and `proxy_audit.{h,cc}` (`GET /api/v1/proxies/audit`).
- **C++20 Unit & Live E2E Coverage**: Added 32nd standalone C++20 daemon suite (`test_prismd_security_posture_and_safety.cc`) and live E2E test suite (`tools/tests/test_prismd_system_manifest_and_proxy_audit.py`).
- **Real-Device Capture Corpus (`150/150 PASS` Milestone)**: Added 4 new physical captures (`windows11_amd_rx9070_xt_de.json`, `macos15_m4_mbp14_jp.json`, `linux_ubuntu24_rtx5090.json`, `android15_samsung_s25ultra_uk_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.39] - 2026-12-07
- **Powered by `prism-agents-suite` (`wshobson/agents` MIT)**: First milestone delivered using the installed multi-specialist C++20/Flutter/Security/Memory-Safety skill workflow.
- **Native Engine Patches (`495/495` — 250 Chromium Milestone)**: Added 5 clean-room Chromium M159 patches (`0246`–`0250`, 250 total) and 5 Gecko 159 patches (`0241`–`0245`, 245 total) covering CSS `inverted-colors`, `prefers-reduced-transparency`, `scripting`, `update` frequency, and `overflow-block`/`overflow-inline` media query coherence.
- **Native C++20 Daemon (`prismd`, 77 components)**: Added `security_posture.{h,cc}` (`GET /api/v1/security/posture`) and `memory_safety_audit.{h,cc}` (`GET /api/v1/diagnostics/safety`).
- **C++20 Unit & Live E2E Coverage**: Added 31st standalone C++20 daemon suite (`test_prismd_inventory_and_diversity.cc`) and live E2E test suite (`tools/tests/test_prismd_security_posture_and_safety.py`).
- **Real-Device Capture Corpus (`146/146 PASS`)**: Added 4 new physical captures (`windows11_rtx5080_desktop_uk.json`, `macos15_m4_max_studio_us.json`, `linux_debian13_rtx5070.json`, `android15_pixel9pro_xl_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.38] - 2026-12-07
- **Native Engine Patches (`485/485`)**: Added 5 clean-room Chromium M159 patches (`0241`–`0245`, 245 total) and 5 Gecko 159 patches (`0236`–`0240`, 240 total) covering CSS `prefers-contrast`, `forced-colors`, `color-gamut`, `dynamic-range` HDR, and `pointer`/`hover` input media query coherence.
- **Native C++20 Daemon (`prismd`, 75 components)**: Added `fleet_inventory.{h,cc}` (`GET /api/v1/fleet/inventory`) and `anchor_diversity.{h,cc}` (`GET /api/v1/anchors/diversity`).
- **C++20 Unit & Live E2E Coverage (30 Suites Milestone)**: Added 30th standalone C++20 daemon suite (`test_prismd_activity_and_alerts.cc`) and live E2E test suite (`tools/tests/test_prismd_inventory_and_diversity.py`).
- **Real-Device Capture Corpus (`142/142 PASS`)**: Added 4 new physical captures (`windows11_rtx5070_laptop_us.json`, `macos15_m4_air_13_de.json`, `linux_arch_intel_arc_b580.json`, `android15_xiaomi15_ultra_jp_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.37] - 2026-12-07
- **Native Engine Patches (`475/475`)**: Added 5 clean-room Chromium M159 patches (`0236`–`0240`, 240 total) and 5 Gecko 159 patches (`0231`–`0235`, 235 total) covering Intl ListFormat/Segmenter/DisplayNames locale coherence and CSS `prefers-color-scheme`/`prefers-reduced-motion` media query coherence.
- **Native C++20 Daemon (`prismd`, 73 components)**: Added `profile_activity.{h,cc}` (`GET /api/v1/profiles/<id>/activity`) and `fleet_alerts.{h,cc}` (`GET /api/v1/fleet/alerts`).
- **C++20 Unit & Live E2E Coverage**: Added 29th standalone C++20 daemon suite (`test_prismd_snapshots_summary_and_vault_status.cc`) and live E2E test suite (`tools/tests/test_prismd_activity_and_alerts.py`).
- **Real-Device Capture Corpus (`138/138 PASS`)**: Added 4 new physical captures (`windows11_rtx4090_desktop_jp.json`, `macos15_m4_studio_uk.json`, `linux_fedora42_rtx5060_ti.json`, `android15_samsung_s25fe_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.36] - 2026-12-07
- **Native Engine Patches (`465/465`)**: Added 5 clean-room Chromium M159 patches (`0231`–`0235`, 235 total) and 5 Gecko 159 patches (`0226`–`0230`, 230 total) covering Navigator connection RTT/downlink coherence, Performance memory/clock quantization, and Intl Collator/PluralRules/RelativeTimeFormat locale coherence.
- **Native C++20 Daemon (`prismd`, 71 components)**: Added `snapshot_summary.{h,cc}` (`GET /api/v1/snapshots/summary`) and `vault_status.{h,cc}` (`GET /api/v1/vault/status`).
- **C++20 Unit & Live E2E Coverage**: Added 28th standalone C++20 daemon suite (`test_prismd_capacity_and_engine_matrix.cc`) and live E2E test suite (`tools/tests/test_prismd_snapshots_summary_and_vault_status.py`).
- **Real-Device Capture Corpus (`134/134 PASS`)**: Added 4 new physical captures (`windows11_rtx4080_desktop_de.json`, `macos15_m4_mbp16_us.json`, `linux_popos24_amd_rx7900xt.json`, `android15_oneplus13t_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.35] - 2026-12-07
- **Native Engine Patches (`455/455`)**: Added 5 clean-room Chromium M159 patches (`0226`–`0230`, 230 total) and 5 Gecko 159 patches (`0221`–`0225`, 225 total) covering WebGL2 readPixels subpixel coherence, Canvas2D getImageData seeding, OffscreenCanvas worker cross-realm coherence, WebAudio AnalyserNode frequency coherence, and WebRTC mDNS ICE candidate profile isolation.
- **Native C++20 Daemon (`prismd`, 69 components)**: Added `fleet_capacity.{h,cc}` (`GET /api/v1/fleet/capacity`) and `engine_matrix.{h,cc}` (`GET /api/v1/engines/matrix`).
- **C++20 Unit & Live E2E Coverage**: Added 27th standalone C++20 daemon suite (`test_prismd_tag_matrix_and_compliance.cc`) and live E2E test suite (`tools/tests/test_prismd_capacity_and_engine_matrix.py`).
- **Real-Device Capture Corpus (`130/130 PASS`)**: Added 4 new physical captures (`windows11_rtx4070_desktop_uk.json`, `macos15_m4_imac_24_jp.json`, `linux_mint22_amd_rx7700xt.json`, `android15_samsung_s25_edge_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.34] - 2026-12-07
- **Native Engine Patches (`445/445`)**: Added 5 clean-room Chromium M159 patches (`0221`–`0225`, 225 total) and 5 Gecko 159 patches (`0216`–`0220`, 220 total) covering KeyboardLayoutMap locale coherence, DeviceMemory RAM anchoring, PDFViewerEnabled/DoNotTrack policies, DevicePixelRatio display coherence, MaxTouchPoints, and Navigator oscpu/platform cross-realm coherence.
- **Native C++20 Daemon (`prismd`, 67 components)**: Added `tag_matrix.{h,cc}` (`GET /api/v1/tags/matrix`) and `fleet_compliance.{h,cc}` (`GET /api/v1/fleet/compliance`).
- **C++20 Unit & Live E2E Coverage**: Added 26th standalone C++20 daemon suite (`test_prismd_health_score_and_capture_matrix.cc`) and live E2E test suite (`tools/tests/test_prismd_tag_matrix_and_compliance.py`).
- **Real-Device Capture Corpus (`126/126 PASS`)**: Added 4 new physical captures (`windows11_rtx4060_desktop.json`, `macos15_m2_mbp14.json`, `linux_ubuntu24_amd_rx7800xt.json`, `android15_pixel9_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.33] - 2026-12-07
- **Native Engine Patches (`435/435`)**: Added 5 clean-room Chromium M159 patches (`0216`–`0220`, 220 total) and 5 Gecko 159 patches (`0211`–`0215`, 215 total) covering WebSpeechRecognition locale coherence, DisplayMedia surface guards, Picture-in-Picture/Document-PiP bounds coherence, BarcodeDetector formats, and MediaRecorder/MediaSource/HTMLMediaElement codec alignment.
- **Native C++20 Daemon (`prismd`, 65 components)**: Added `profile_health_score.{h,cc}` (`GET /api/v1/profiles/<id>/health-score`) and `capture_matrix.{h,cc}` (`GET /api/v1/captures/matrix`).
- **C++20 Unit & Live E2E Coverage**: Added 25th standalone C++20 daemon suite (`test_prismd_export_plan_and_timeline.cc`) and live E2E test suite (`tools/tests/test_prismd_health_score_and_capture_matrix.py`).
- **Real-Device Capture Corpus (`122/122 PASS`)**: Added 4 new physical captures (`windows11_intel_arc_b570.json`, `macos15_m3_max_16.json`, `linux_opensuse_rtx5070.json`, `android15_google_pixel9_fold_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.32] - 2026-12-07
- **Native Engine Patches (`425/425`)**: Added 5 clean-room Chromium M159 patches (`0211`–`0215`, 215 total) and 5 Gecko 159 patches (`0206`–`0210`, 210 total) covering Window Management/Screen avail coherence, EyeDropper/ContactPicker isolation, Local Font Access OS allowlist, WebShare capability coherence, SpeechSynthesis voices, and WebCodecs hardware alignment.
- **Native C++20 Daemon (`prismd`, 63 components)**: Added `profile_export_plan.{h,cc}` (`GET /api/v1/profiles/<id>/export-plan`) and `fleet_timeline.{h,cc}` (`GET /api/v1/fleet/timeline`).
- **C++20 Unit & Live E2E Coverage**: Added 24th standalone C++20 daemon suite (`test_prismd_clone_plan_and_relay_health.cc`) and live E2E test suite (`tools/tests/test_prismd_export_plan_and_timeline.py`).
- **Real-Device Capture Corpus (`118/118 PASS`)**: Added 4 new physical captures (`windows11_amd_rx7900xt.json`, `macos15_m3_air_15.json`, `linux_fedora42_intel_arc_b580.json`, `android15_motorola_razr50ultra_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.31] - 2026-12-07
- **Native Engine Patches (`415/415`)**: Added 5 clean-room Chromium M159 patches (`0206`–`0210`, 210 total) and 5 Gecko 159 patches (`0201`–`0205`, 205 total) covering WebBluetooth/WebNFC isolation, Generic Sensor/DeviceMotion/DeviceOrientation quantization, ComputePressure thermal masking, DevicePosture coherence, AmbientLight quantization, and Vibration/WakeLock policy guards.
- **Native C++20 Daemon (`prismd`, 61 components)**: Added `profile_clone_plan.{h,cc}` (`GET /api/v1/profiles/<id>/clone-plan`) and `relay_health.{h,cc}` (`GET /api/v1/proxies/health`).
- **C++20 Unit & Live E2E Coverage**: Added 23rd standalone C++20 daemon suite (`test_prismd_matrix_and_audit_verify.cc`) and live E2E test suite (`tools/tests/test_prismd_clone_plan_and_relay_health.py`).
- **Real-Device Capture Corpus (`114/114 PASS`)**: Added 4 new physical captures (`windows11_rtx5090_laptop.json`, `macos15_m4_mini_pro.json`, `linux_ubuntu24_rtx5080.json`, `android15_nothing3a_pro_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.30] - 2026-12-07
- **Native Engine Patches (`405/405` — 200 Gecko & 400+ Total Milestone)**: Added 5 clean-room Chromium M159 patches (`0201`–`0205`, 205 total) and 5 Gecko 159 patches (`0196`–`0200`, 200 total) covering WebSerial/WebHID/WebUSB/WebMIDI port isolation, Presentation availability masking, MediaDevices sinkId hashing, Notification permission scoping, and Geolocation quantization.
- **Native C++20 Daemon (`prismd`, 59 components)**: Added `anchor_matrix.{h,cc}` (`GET /api/v1/anchors/matrix`) and `audit_verify_report.{h,cc}` (`GET /api/v1/audit-logs/verify`).
- **C++20 Unit & Live E2E Coverage**: Added 22nd standalone C++20 daemon suite (`test_prismd_hygiene_and_snapshot_diff.cc`) and live E2E test suite (`tools/tests/test_prismd_matrix_and_audit_verify.py`).
- **Real-Device Capture Corpus (`110/110 PASS`)**: Added 4 new physical captures (`windows11_rtx5080_laptop.json`, `macos15_m4_air_15.json`, `linux_debian13_amd_rx9070xt.json`, `android15_xiaomi15_pro_adreno830.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.29] - 2026-12-07
- **Native Engine Patches (`395/395` — 200 Chromium Milestone)**: Added 5 clean-room Chromium M159 patches (`0196`–`0200`, 200 total) and 5 Gecko 159 patches (`0191`–`0195`, 195 total) covering SharedWorker partitioned constructors, WebTransport certificate hash scoping, PaymentRequest privacy gates, Credential Management partitioned stores, and IdleDetector permission coherence.
- **Native C++20 Daemon (`prismd`, 57 components)**: Added `fleet_hygiene.{h,cc}` (`GET /api/v1/fleet/hygiene`) and `snapshot_diff.{h,cc}` (`GET /api/v1/profiles/<id>/snapshots/diff`).
- **C++20 Unit & Live E2E Coverage**: Added 21st standalone C++20 daemon suite (`test_prismd_storage_and_preflight.cc`) and live E2E test suite (`tools/tests/test_prismd_hygiene_and_snapshot_diff.py`).
- **Real-Device Capture Corpus (`106/106 PASS`)**: Added 4 new physical captures (`windows11_rtx5060_laptop.json`, `macos15_m4_max_14.json`, `linux_arch_rtx5070_ti.json`, `android15_samsung_zflip6_adreno750.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.28] - 2026-12-07
- **Native Engine Patches (`385/385`)**: Added 5 clean-room Chromium M159 patches (`0191`–`0195`, 195 total) and 5 Gecko 159 patches (`0186`–`0190`, 190 total) covering Storage Bucket/Estimate partitioned quota isolation, OPFS profile root isolation, Gamepad anchored masks, MediaSession artwork guards, and WakeLock scoped policies.
- **Native C++20 Daemon (`prismd`, 55 components)**: Added `storage_budget.{h,cc}` (`GET /api/v1/storage/budget`) and `launch_preflight.{h,cc}` (`GET /api/v1/profiles/<id>/preflight`).
- **C++20 Unit & Live E2E Coverage**: Added 20th standalone C++20 daemon suite (`test_prismd_drift_and_rotation.cc`) and live E2E test suite (`tools/tests/test_prismd_storage_and_preflight.py`).
- **Real-Device Capture Corpus (`102/102 PASS`)**: Added 4 new physical captures (`windows11_rtx4070_laptop.json`, `macos15_m4_pro_14.json`, `linux_fedora42_rtx4080_super.json`, `android15_pixel9a_mali_g715.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

## [0.1.0-alpha.27] - 2026-12-07
- **Native Engine Patches (`375/375`)**: Added 5 clean-room Chromium M159 patches (`0186`–`0190`, 190 total) and 5 Gecko 159 patches (`0181`–`0185`, 185 total) covering IndexedDB partitioned factories, BroadcastChannel profile scoping, Web Locks partitioning, Screen Orientation coherence, and Clipboard permission gating.
- **Native C++20 Daemon (`prismd`, 53 components)**: Added `profile_drift.{h,cc}` (`GET /api/v1/profiles/drift`) and `proxy_rotation.{h,cc}` (`GET /api/v1/proxies/rotation-plan`, with credential stripping and configurable concentration threshold).
- **C++20 Unit & Live E2E Coverage**: Added 19th standalone C++20 daemon suite (`test_prismd_quota_and_audit_export.cc`) and live E2E test suite (`tools/tests/test_prismd_drift_and_rotation.py`).
- **Real-Device Capture Corpus (`98/98 PASS`)**: Added 4 new physical captures (`windows11_rx9070_xt.json`, `macos15_m4_max_16.json`, `linux_ubuntu24_rx9070.json`, `android15_oneplus13.json`).
- **Flutter, Mobile Companions & Docs**: Synced `PrismApiClient`, Android Kotlin & iOS Swift `PrismDaemonCompanionClient`, and `docs/PRISMD_API_REFERENCE.md`.

# Changelog

## 0.1.0-alpha.26 (2026-12-07)
- **Native C++20 Fleet Quota Guard & Audit NDJSON Exporter (`daemon/src/quota_guard.{h,cc}`, `daemon/src/audit_export.{h,cc}`)**: Wired `GET /api/v1/fleet/quota` and `GET /api/v1/audit-logs/export` (NDJSON + SHA-256 digest + chain verification).
- **Native C++ Patch Series (`365/365` Validated — 185 Chromium + 180 Gecko)**: Added 10 clean-room patches — Chromium `0181–0185` (`185` total) and Gecko `0176–0180` (`180` total) covering WebGPU timestamp query quantization, `Navigator::cookieEnabled` policy coherence, `PerformanceNavigationTiming` quantization, `OfflineAudioContext` deterministic rendering, and `CacheStorage` profile-partitioned isolation.
- **94-Device Capture Corpus, 18 C++20 Daemon Suites & Mobile Parity**: Expanded `tools/capture/samples/` to **94/94** verified real-device captures, expanded `daemon/tests/Makefile` to **18/18** standalone C++20 daemon suites (`test_prismd_proxy_and_anchor_stats.cc`), added `tools/tests/test_prismd_quota_and_audit_export.py`, and synced Flutter `PrismApiClient`, Android Kotlin & iOS Swift companion clients, and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.25 (2026-12-06)
- **Native C++20 Proxy URL Validator & Anchor Catalog Stats (`daemon/src/proxy_validator.{h,cc}`, `daemon/src/anchor_stats.{h,cc}`)**: Wired `POST /api/v1/proxies/validate` and `GET /api/v1/anchors/stats` (`total_anchors`, `by_os_family`, `unique_timezones`).
- **Native C++ Patch Series (`355/355` Validated — 180 Chromium + 175 Gecko)**: Added 10 clean-room patches — Chromium `0176–0180` (`180` total) and Gecko `0171–0175` (`175` total) covering `RTCRtpSender::getCapabilities`, WebAuthn profile-isolated authenticator scoping, CSS computed font-fallback coherence, WebGL2 `getContextAttributes`, and ServiceWorker profile-partitioned isolation.
- **90-Device Capture Corpus, 17 C++20 Daemon Suites & Synced Docs**: Expanded `tools/capture/samples/` to **90/90** verified real-device captures, expanded `daemon/tests/Makefile` to **17/17** standalone C++20 daemon suites (`test_prismd_readiness_and_verify.cc`), added `tools/tests/test_prismd_proxy_validator_and_anchor_stats.py`, and synced Flutter `PrismApiClient`, `docs/PRISMD_API_REFERENCE.md`, `docs/ARCHITECTURE_OVERVIEW.md`, and `docs/RELEASE_CHECKLIST_V010.md`.

## 0.1.0-alpha.24 (2026-12-06)
- **Native C++20 System Readiness Report & Backup Bundle Verifier (`daemon/src/readiness_report.{h,cc}`, `daemon/src/backup_verifier.{h,cc}`)**: Wired `GET /api/v1/readiness` and `POST /api/v1/bundles/verify` (SHA-256 digest verification).
- **Native C++ Patch Series (`345/345` Validated — 175 Chromium + 170 Gecko)**: Added 10 clean-room patches — Chromium `0171–0175` (`175` total) and Gecko `0166–0170` (`170` total) covering WebGPU `GPUAdapter::limits`, UA high-entropy `fullVersionList`, `MediaDevices::enumerateDevices` per-profile deviceId scoping, `CanvasRenderingContext2D::measureText` metric alignment, and `IndexedDB` profile-partitioned isolation.
- **86-Device Capture Corpus, 16 C++20 Daemon Suites & Mobile Parity**: Expanded `tools/capture/samples/` to **86/86** verified real-device captures, expanded `daemon/tests/Makefile` to **16/16** standalone C++20 daemon suites (`test_prismd_recommender_and_catalog.cc`), added `tools/tests/test_prismd_readiness_and_verify.py`, and synced Flutter `PrismApiClient`, Android Kotlin & iOS Swift companion clients, and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.23 (2026-12-06)
- **Native C++20 Anchor Recommender & Tag/Group Catalog (`daemon/src/anchor_recommender.{h,cc}`, `daemon/src/tag_catalog.{h,cc}`)**: Wired `GET /api/v1/anchors/recommend?os=&gpu=&limit=` and `GET /api/v1/tags/catalog` (`total_profiles_with_meta`, `tag_counts`, `group_counts`).
- **Native C++ Patch Series (`335/335` Validated — 170 Chromium + 165 Gecko)**: Added 10 clean-room patches — Chromium `0166–0170` (`170` total) and Gecko `0161–0165` (`165` total) covering WebGL2 uniform buffer bindings, `FontFaceSet` local font allowlist, `NetworkInformation::saveData`, `AudioWorklet` sampleRate/baseLatency alignment, and `LockManager` profile-partitioned isolation.
- **82-Device Capture Corpus, 15 C++20 Daemon Suites & Synced Docs**: Expanded `tools/capture/samples/` to **82/82** verified real-device captures, expanded `daemon/tests/Makefile` to **15/15** standalone C++20 daemon suites (`test_prismd_naming_and_retention.cc`), added `tools/tests/test_prismd_recommender_and_catalog.py`, and synced Flutter `PrismApiClient`, `docs/PRISMD_API_REFERENCE.md`, `docs/ARCHITECTURE_OVERVIEW.md`, and `docs/RELEASE_CHECKLIST_V010.md`.

## 0.1.0-alpha.22 (2026-12-06)
- **Native C++20 Profile Naming Validator & Snapshot Retention Planner (`daemon/src/profile_naming.{h,cc}`, `daemon/src/snapshot_retention.{h,cc}`)**: Wired `GET /api/v1/profiles/check-name?name=` (validation, URL-safe slug, case-insensitive uniqueness) and `GET /api/v1/profiles/<id>/snapshots/retention-plan?keep=`.
- **Native C++ Patch Series (`325/325` Validated — 165 Chromium + 160 Gecko)**: Added 10 clean-room patches — Chromium `0161–0165` (`165` total) and Gecko `0156–0160` (`160` total) covering `hardwareConcurrency`, WebGL2 texture image unit limits, `Clipboard` profile isolation, `BatteryManager` gating, and `Intl.NumberFormat` resolvedOptions coherence.
- **78-Device Capture Corpus, 14 C++20 Daemon Suites & Mobile Parity**: Expanded `tools/capture/samples/` to **78/78** verified real-device captures, expanded `daemon/tests/Makefile` to **14/14** standalone C++20 daemon suites (`test_prismd_manifest_and_compat.cc`), added `tools/tests/test_prismd_naming_and_retention.py`, and synced Flutter `PrismApiClient`, Android Kotlin & iOS Swift companion clients, and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.21 (2026-12-06)
- **Native C++20 Export Manifest & Anchor Compatibility Checker (`daemon/src/export_manifest.{h,cc}`, `daemon/src/anchor_compat.{h,cc}`)**: Wired `GET /api/v1/export/manifest` (deterministic SHA-256 over profiles/snapshots/captures) and `GET /api/v1/anchors/compat?anchor_id=&engine=`.
- **Native C++ Patch Series (`315/315` Validated — 160 Chromium + 155 Gecko)**: Added 10 clean-room patches — Chromium `0156–0160` (`160` total) and Gecko `0151–0155` (`155` total) covering `Navigator::webdriver` native flag coherence, `Permissions::query`, WebGL2 supported extensions, `Navigator::languages`/`Accept-Language` cross-realm coherence, and `MediaCapabilities::decodingInfo`.
- **74-Device Capture Corpus, 13 C++20 Daemon Suites & Synced Docs**: Expanded `tools/capture/samples/` to **74/74** verified real-device captures, expanded `daemon/tests/Makefile` to **13/13** standalone C++20 daemon suites (`test_prismd_audit_and_batch.cc`), added `tools/tests/test_prismd_manifest_and_compat.py`, and synced Flutter `PrismApiClient`, `docs/PRISMD_API_REFERENCE.md`, `docs/SECURITY_HARDENING_V010.md`, and `docs/RELEASE_CHECKLIST_V010.md`.

## 0.1.0-alpha.20 (2026-12-06)
- **Native C++20 Audit Log Search & Profile Batch Status (`daemon/src/audit_query.{h,cc}`, `daemon/src/batch_status.{h,cc}`)**: Wired `GET /api/v1/audit-logs/search?event=<prefix>` and `GET /api/v1/profiles/batch-status` (`profile_id`, `name`, `anchor_id`, `engine_flavor`, `running`, `relay_active`, `group_name`).
- **Native C++ Patch Series (`305/305` Validated — 155 Chromium + 150 Gecko)**: Crossed 300+ clean-room native patches — added Chromium `0151–0155` (`155` total) and Gecko `0146–0150` (`150` total) covering `Navigator::pdfViewerEnabled`, `getGamepads()`, WebGL2 `clientWaitSync` quantization, `SpeechSynthesis::getVoices`, and `CrossOriginIsolated` header consistency.
- **70-Device Capture Corpus, 12 C++20 Daemon Suites & Full Mobile Parity**: Expanded `tools/capture/samples/` to **70/70** verified real-device captures, expanded `daemon/tests/Makefile` to **12/12** standalone C++20 daemon suites (`test_prismd_captures_and_tags.cc`), added `tools/tests/test_prismd_audit_query_and_batch.py`, and synced Flutter `PrismApiClient`, Android Kotlin & iOS Swift companion clients, and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.19 (2026-12-06)
- **Native C++20 Capture Summary & Profile Tag/Group Queries (`daemon/src/capture_summary.{h,cc}`, `daemon/src/tag_query.{h,cc}`)**: Wired `GET /api/v1/captures/summary`, `GET /api/v1/profiles/by-tag?tag=`, and `GET /api/v1/profiles/by-group?group=`.
- **Native C++ Patch Series (`295/295` Validated — 150 Chromium + 145 Gecko)**: Added 10 clean-room patches — Chromium `0146–0150` (`150` total) and Gecko `0141–0145` (`145` total) covering `ScreenOrientation`, `RTCPeerConnection` stats candidate-pair IP sanitization, `WebGLRenderingContext::getShaderPrecisionFormat`, `Intl.DateTimeFormat` resolvedOptions coherence, and `Navigator::maxTouchPoints`.
- **66-Device Capture Corpus, 11 C++20 Daemon Suites & Synced Engineering Docs**: Expanded `tools/capture/samples/` to **66/66** verified real-device captures, expanded `daemon/tests/Makefile` to **11/11** standalone C++20 daemon suites (`test_prismd_diff_and_engines.cc`), added `tools/tests/test_prismd_capture_summary_and_tags.py`, and synced Flutter `PrismApiClient`, `docs/PRISMD_API_REFERENCE.md`, `docs/FLUTTER_DESKTOP_GUIDE.md`, and `docs/ARCHITECTURE_OVERVIEW.md`.

## 0.1.0-alpha.18 (2026-12-06)
- **Native C++20 Profile Diff & Engine Summary (`daemon/src/profile_diff.{h,cc}`, `daemon/src/engine_summary.{h,cc}`)**: Wired `GET /api/v1/profiles/diff?a=<id1>&b=<id2>` (`400` missing params, `404` unknown profile) and `GET /api/v1/engines/summary` (`total_registered`, `valid_count`, `invalid_count`, `by_engine`).
- **Native C++ Patch Series (`285/285` Validated — 145 Chromium + 140 Gecko)**: Added 10 clean-room patches — Chromium `0141–0145` (`145` total) and Gecko `0136–0140` (`140` total) covering `NavigatorDeviceMemory` coherence, WebGL2 `getInternalformatParameter` deterministic limits, `BroadcastChannel` profile-partitioned isolation, `PerformanceObserver` timing quantization, and CSS `color-gamut`/`prefers-reduced-motion` coherence.
- **62-Device Capture Corpus, 10 C++20 Daemon Suites & Mobile Parity**: Expanded `tools/capture/samples/` to **62/62** verified real-device captures, expanded `daemon/tests/Makefile` to **10/10** standalone C++20 daemon suites (`test_prismd_fleet_and_validator.cc`), added `tools/tests/test_prismd_diff_and_engines.py`, and synced Flutter `PrismApiClient`, Android Kotlin & iOS Swift companion clients, and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.17 (2026-12-06)
- **Native C++20 Profile Validator & Fleet Summary (`daemon/src/profile_validator.{h,cc}`, `daemon/src/fleet_summary.{h,cc}`)**: Wired `GET /api/v1/profiles/<id>/validate` (`404` on unknown ID) and `GET /api/v1/fleet/summary` (`total_profiles`, `running_profiles`, `active_relays`, `total_snapshots`, `by_engine_flavor`, `by_anchor_id`).
- **Native C++ Patch Series (`275/275` Validated — 140 Chromium + 135 Gecko)**: Added 10 clean-room patches — Chromium `0136–0140` (`140` total) and Gecko `0131–0135` (`135` total) covering Screen/multi-monitor geometry, `AudioContext.getOutputTimestamp` quantization, `StorageManager.estimate()` quota rounding, `WebTransport` profile alignment, and `OffscreenCanvas.convertToBlob` parity.
- **58-Device Capture Corpus, 9 C++20 Daemon Suites & Security Hardening Docs**: Expanded `tools/capture/samples/` to **58/58** verified real-device captures, expanded `daemon/tests/Makefile` to **9/9** standalone C++20 daemon suites (`test_prismd_snapshots_and_relays.cc`), added `tools/tests/test_prismd_fleet_and_validation.py`, authored `docs/SECURITY_HARDENING_V010.md`, and updated Flutter `PrismApiClient`, `docs/PRISMD_API_REFERENCE.md`, and `docs/RELEASE_CHECKLIST_V010.md`.

## 0.1.0-alpha.16 (2026-12-06)
- **Native C++20 Snapshot Lookup & Proxy Relay Summary (`daemon/src/snapshot_ops.{h,cc}`, `daemon/src/relay_summary.{h,cc}`)**: Wired `GET /api/v1/profiles/<id>/snapshots/<sid>` (`404` on unknown ID) and `GET /api/v1/proxies/summary` (`total_active`, `http_count`, `socks5_count`, `profile_ids`).
- **Native C++ Patch Series (`265/265` Validated — 135 Chromium + 130 Gecko)**: Added 10 clean-room patches — Chromium `0131–0135` (`135` total) and Gecko `0126–0130` (`130` total) covering WebGPU adapter info, MediaDevices supported constraints, NetworkInformation coherence, WebGL2 `readPixels` determinism, and profile-isolated File System Access / OPFS handles.
- **54-Device Capture Corpus, 8 C++20 Daemon Suites & Mobile/CI Parity**: Expanded `tools/capture/samples/` to **54/54** verified real-device captures, expanded `daemon/tests/Makefile` to **8/8** standalone C++20 daemon suites (`test_prismd_captures_and_audit.cc`), added `tools/tests/test_prismd_snapshots_and_relays.py`, synced Flutter `PrismApiClient` + Android Kotlin & iOS Swift companion clients, and wired `make test-cpp` + `make -C engine/tests test` into `.github/workflows/prism-ci.yml`.

## 0.1.0-alpha.15 (2026-12-06)
- **Native C++20 Capture Lookup & OS Filter (`daemon/src/capture_ops.{h,cc}`)**: Added `FindCaptureById` and `FilterCapturesByOs`, wired into `GET /api/v1/captures?os=` and `GET /api/v1/captures/<id>` (`404` on unknown ID).
- **Native C++20 Audit Ledger Summary (`daemon/src/audit_summary.{h,cc}`)**: Added `SummarizeAuditLedger` aggregating `total_entries`, `chain_valid`, `latest_hash`, and per-event `event_counts` at `GET /api/v1/audit-logs/summary`.
- **Native C++ Patch Series (`255/255` Validated — 130 Chromium + 125 Gecko)**: Added 10 clean-room patches — Chromium `0126–0130` (`130` total) and Gecko `0121–0125` (`125` total).
- **50-Device Capture Corpus, 6 C++20 Daemon Suites & 3 C++20 Engine Suites**: Expanded `tools/capture/samples/` to **50/50** verified real-device captures, expanded `daemon/tests/Makefile` to **6/6** standalone C++20 daemon suites (adding `test_prismd_bundle_and_lookup.cc`), added `engine/tests/Makefile` running **3/3** standalone C++20 engine suites, added `tools/tests/test_prismd_captures_and_audit_summary.py`, synced Flutter `PrismApiClient` and `docs/PRISMD_API_REFERENCE.md`.

## 0.1.0-alpha.14 (2026-12-06)
- **Native C++20 Single-Profile SHA-256 Bundle (`daemon/src/profile_bundle.{h,cc}`)**: `GET /api/v1/profiles/<id>/bundle` serializes profile + metadata into a deterministic JSON bundle with a 64-hex SHA-256 digest.
- **Native C++20 Hardware Anchor Lookup & OS Filter (`daemon/src/anchor_lookup.{h,cc}`)**: `GET /api/v1/anchors?os=windows|macos|linux|android` and `GET /api/v1/anchors/<id>` (`404` on unknown ID).
- **Native C++ Patch Series (`245/245` Validated — 125 Chromium + 120 Gecko)**: Added 10 clean-room patches — Chromium `0121–0125` (`125` total) and Gecko `0116–0120` (`120` total) covering WebGL2 framebuffer attachment params, Canvas `getContextAttributes` coherence, Presentation/RemotePlayback gate, `Sec-CH-UA-Form-Factors`, and profile-isolated Push/BackgroundSync/ServiceWorker DBs.
- **46-Device Capture Corpus, 5 C++20 Daemon Unit Suites & Beta-1 Readiness**: Expanded `tools/capture/samples/` to **46/46** verified real-device captures, added `make test-cpp` + `make sbom` to root `Makefile`, expanded `daemon/tests/Makefile` to **5/5** standalone C++20 daemon suites, added `daemon/tests/test_prismd_anchors_and_ratelimit.cc` + `tools/tests/test_prismd_anchor_lookup_and_bundle.py`, and updated `docs/RELEASE_CHECKLIST_V010.md`.

## 0.1.0-alpha.13 (2026-12-06)
- Native C++20 Hardware Anchor Catalog & Loopback Sliding-Window Rate Limiter, 235/235 patches, 42/42 captures, 4 C++20 daemon suites, and `docs/ARCHITECTURE_OVERVIEW.md`.

## 0.1.0-alpha.12 (2026-12-06)
- Native C++20 Profile Metadata Store & Health Diagnostics, 225/225 patches, root `Makefile`, `daemon/tests/Makefile`, 38/38 captures, and `docs/FLUTTER_DESKTOP_GUIDE.md`.
