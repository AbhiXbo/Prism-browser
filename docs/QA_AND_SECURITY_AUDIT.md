# Prism Browser — QA & Security Compliance Audit (`v0.1.0-alpha.4`)

- **License:** `MIT OR Apache-2.0`
- **Repository:** `prism-browser-v0.1.0-dev`
- **Version (`VERSION`):** `0.1.0-alpha.4`
- **Audit Tool:** `tools/audit_repo_qa.py` (Python 3 standard library only, zero third-party dependencies)
- **Overall Status:** **PASS** (`6 / 6` checks passed, `0` failures, exit code `0`)
- **Audit Scope:** Repository-wide governance, platform hygiene, clean-room licensing and security compliance, Flutter/Dart syntax integrity, CI/CD workflow validity, and C++20 native engine overlay completeness.

## Verification Command

```bash
python3 tools/audit_repo_qa.py
```

Optional flags:
- `--root <path>` — target a custom repository root directory.
- `--output <path>` — persist the structured JSON report to disk in addition to stdout.
- `--compact` — emit single-line JSON for CI log ingestion.

## Audit Gate Summary

| # | Check ID | Status | Verified Result |
| --- | --- | --- | --- |
| 1 | `governance_files` | **PASS** | `7 / 7` required governance files present and non-empty |
| 2 | `no_app_web` | **PASS** | `app/web/` does not exist |
| 3 | `clean_room_compliance` | **PASS** | `0` violations across `409` scanned text files (`16` rules checked; `2` binaries and `2` compliance harnesses skipped) |
| 4 | `dart_syntax_balance` | **PASS** | `25 / 25` Dart files under `app/lib/` balanced (`1,350` `{}` pairs, `6,254` `()` pairs, `0` stack/nesting errors) |
| 5 | `github_workflows` | **PASS** | `3 / 3` workflow YAML files non-empty with valid top-level `name:` and `jobs:` keys |
| 6 | `engine_overlay_cpp20_modules` | **PASS** | `35 / 35` canonical C++20 `.cc` modules present and non-empty under `engine/src_overlay/prism/` |

## Detailed Findings

### 1. Governance Files (`governance_files`)

All seven mandatory repository governance files exist at the repository root and are non-empty:

| File | Size (bytes) | SHA-256 |
| --- | ---: | --- |
| `AGENTS.md` | 5,941 | `db983c8f5665e414cb63cacfbb8c3e1954ce3b43febc78024dacf181ce98f2c2` |
| `GEMINI.md` | 988 | `8783eea430d4b2bf266efc771d24e65474c3c2eb6cf321315a90a16d16724e0c` |
| `LICENSE` | 193 | `75b5da516016b48e45c0d9d2f2a12da62a9264ab957d12b1f6671c1c0fbedeb5` |
| `SECURITY.md` | 797 | `bacb7799c145ad542e09a1fb0d10dbfed9880b8fc527ae6434b62e1bf314c076` |
| `CONTRIBUTING.md` | 721 | `180cdd0459e16e94808d4c4eec86cb06c344ce520e54faf7d8605e8af4288317` |
| `README.md` | 2,433 | `5661167455019f1386be26bd461f505d771ad138347c5aa9c16462a6204de592` |
| `VERSION` | 14 | `0c37d1a6337a8e87a7fc1654fce9f7b2f9813212b2dfb9f1a7cbc388308df2f5` |

### 2. Platform Boundary Hygiene (`no_app_web`)

- Verified `app/web/` is absent (`exists: false`).
- Enforces the `AGENTS.md` rule prohibiting fake browser-in-a-tab web targets; native anti-detect execution remains strictly in C++20 desktop (`windows/`, `linux/`, `macos/`) and Android targets, with iOS scoped strictly to the Companion App.

### 3. Clean-Room & Security Compliance Scan (`clean_room_compliance`)

- **Files Scanned:** `409` text files across the repository at final audit run.
- **Files Skipped:** `2` binary files (detected via binary extension or NUL-byte inspection) and `2` compliance test/audit harnesses (`tools/audit_repo_qa.py`, `tools/tests/test_prismd_native_cpp20_e2e.py`).
- **Rule Categories Verified (`16` rules total, `0` violations):**
  - Zero proprietary DRM / EME identifiers across source, docs, and scripts.
  - Zero copyleft license identifiers or copyleft fork references (`MIT OR Apache-2.0` clean-room compliance).
  - Zero JavaScript fingerprint-injection mechanisms (no CDP preload script injection, no MV3 spoofing extension hooks).
  - Zero proprietary DRM or proprietary codec build flags enabled across `engine/build/` GN and mozconfig files.

### 4. Flutter / Dart Delimiter Integrity (`dart_syntax_balance`)

- **Files Checked:** `25` `.dart` files across `app/lib/**`.
- **Method:** Dart-aware lexical scanner stripping `//` line comments, nested `/* ... */` block comments, raw strings, triple-quoted strings, and escaped quoted strings before verifying both total counts and LIFO stack nesting for `{}` and `()`.
- **Verified Totals:** `1,350` balanced `{}` pairs and `6,254` balanced `()` pairs across all `25` files; `0` unmatched or unclosed delimiters.

### 5. GitHub Actions CI Workflows (`github_workflows`)

All `3` workflow files under `.github/workflows/*.yml` are non-empty and declare valid top-level `name:` and `jobs:` sections with concrete job definitions:

| Workflow File | Size (bytes) | Top-Level `name:` | Jobs Defined |
| --- | ---: | --- | --- |
| `.github/workflows/build-native-engines.yml` | 21,209 | Prism Browser v0.0.1-alpha-b11 — Native Engine Builds (Chromium M159 & Gecko 159) | `preflight-policy-check`, `build-chromium-m159`, `build-gecko-159`, `aggregate-sha256sums` |
| `.github/workflows/build-native-prismd.yml` | 6,112 | Build & Verify Native C++20 prismd & libprism_engine | `build-native-prismd` |
| `.github/workflows/build-prism-flutter-cpp20.yml` | 1,945 | Prism Browser v0.0.1-alpha-b12 — Desktop/Mobile Flutter Manager & C++20 Engine CI | `cpp20-engine-and-e2e`, `flutter-profile-manager` |

### 6. C++20 Engine Overlay Completeness (`engine_overlay_cpp20_modules`)

All `35 / 35` canonical C++20 anti-detect engine overlay `.cc` modules are present and non-empty under `engine/src_overlay/prism/` (`0` missing, `0` unexpected, `0` empty):

1. `engine/src_overlay/prism/audio/prism_audio_farbler.cc`
2. `engine/src_overlay/prism/autofill_vault/prism_autofill_isolation.cc`
3. `engine/src_overlay/prism/canvas/prism_canvas_farbler.cc`
4. `engine/src_overlay/prism/clipboard/prism_clipboard_notifications.cc`
5. `engine/src_overlay/prism/cursor_biometrics/prism_cursor_biometrics.cc`
6. `engine/src_overlay/prism/fonts/prism_fonts_metrics.cc`
7. `engine/src_overlay/prism/geolocation/prism_geolocation_coords.cc`
8. `engine/src_overlay/prism/hardware_bus/prism_nfc_serial_midi_guard.cc`
9. `engine/src_overlay/prism/intl/prism_intl_collator_locale.cc`
10. `engine/src_overlay/prism/keyboard_css/prism_keyboard_css_color.cc`
11. `engine/src_overlay/prism/math/prism_math_float_precision.cc`
12. `engine/src_overlay/prism/media/prism_media_devices.cc`
13. `engine/src_overlay/prism/peripheral/prism_usb_hid_bluetooth.cc`
14. `engine/src_overlay/prism/plugins/prism_pdf_plugin_mime.cc`
15. `engine/src_overlay/prism/profile_loader/prism_profile_loader.cc`
16. `engine/src_overlay/prism/rects/prism_client_rects.cc`
17. `engine/src_overlay/prism/screen/prism_screen_viewport.cc`
18. `engine/src_overlay/prism/secondary/prism_battery_gamepad_speech.cc`
19. `engine/src_overlay/prism/sensors/prism_sensor_permission_api.cc`
20. `engine/src_overlay/prism/socks5_media_caps/prism_socks5_rfc1929_media_caps.cc`
21. `engine/src_overlay/prism/speech/prism_speech_voices_synth.cc`
22. `engine/src_overlay/prism/storage/prism_storage_quota.cc`
23. `engine/src_overlay/prism/timezone/prism_timezone_icu.cc`
24. `engine/src_overlay/prism/timing/prism_performance_timing.cc`
25. `engine/src_overlay/prism/tls/prism_tls_ja4_profile.cc`
26. `engine/src_overlay/prism/ua/prism_ua_metadata.cc`
27. `engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.cc`
28. `engine/src_overlay/prism/webauthn_fido2/prism_webauthn_fido2_guard.cc`
29. `engine/src_overlay/prism/webcodecs/prism_webcodecs_hardware.cc`
30. `engine/src_overlay/prism/webgl/prism_webgl_limits.cc`
31. `engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.cc`
32. `engine/src_overlay/prism/webgpu/prism_webgpu_adapter.cc`
33. `engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.cc`
34. `engine/src_overlay/prism/webrtc/prism_webrtc_sdp.cc`
35. `engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.cc`
