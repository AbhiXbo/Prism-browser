<!-- Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0 -->
# Prism Browser — Engineering Roadmap & Verification Plan

**Status:** Active (`v0.1.0-alpha.90` baseline, updated `2026-12-12`)  
**Architecture Lock:** Permanently locked 2-Layer Native C++20 (`engine/` + `daemon/prismd`) + Flutter (`app/` Desktop + Android/iOS Companion). Zero JavaScript fingerprint injection, zero `app/web/`, zero copyleft code (`100% MIT OR Apache-2.0`), strict `127.0.0.1` loopback control plane.

---

## 1. Current Verified Baseline (`v0.1.0-alpha.90`)

| Subsystem | Verified Empirical State | Where Verified |
| :--- | :--- | :--- |
| **C++20 Engine Overlay (`engine/`)** | 35 modules (`25,021` lines), 64 C-ABI symbols, 100% SPDX, GCC 12.2 `-Werror` + MSVC 19.52 clean | Local Linux + GitHub Actions (`48851832467`, `48851832474`) |
| **Upstream Engine Patches** | 8/8 applyable patches (`5` Chromium `159.0.8131.1` + `3` Gecko `FIREFOX_159_0_RELEASE`), 0 dead `design/` stubs | `verify_patch_series.py` + dry-run all 3 OS targets |
| **C++20 Control Daemon (`daemon/prismd`)** | 177 components (`352` files across 8 subsystems, `41,101` lines), AES-256-GCM vault, HTTP+SOCKS5 relay, SHA-256 ledger | Local Linux (`--self-test`, E2E HTTP tests, M3 workflow QA) + GitHub Actions (`linux-x64`, `windows-x64`) |
| **Real-Device Capture Corpus** | 410/410 captures PASS (`100` Android, `119` Linux, `84` macOS, `107` Windows), 44 hardware anchors | `validate_capture_corpus.py` |
| **Flutter Studio & Mobile (`app/`)** | 25 Dart files (`14` screens, `29,596` lines), 64/64 `dart:ffi` symbols, 144/144 Flutter GET + POST live `prismd` contract PASS, 149/149 Android/iOS companion endpoints PASS | Local live E2E (`test_prismd_flutter_api_live_e2e.py`, `test_prismd_mobile_companion_live_e2e.py`) + CI golden tests |
| **QA & Supply Chain** | 6/6 QA gates PASS, CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), 0 tracked ELF/PE/Mach-O binaries | `make sbom && make check` |

---

## 2. Honest Testing Gap Matrix (What Must Be Closed Next)

| Area | Tested Live Today? | Exact Gap | Target Milestone |
| :--- | :--- | :--- | :--- |
| `libprism_engine.so` + `prismd` C++20 | **Yes (Local + CI)** | All core, adversarial, memory (`0 KiB` VmRSS growth), M3 workflow QA, and extended C-ABI suites pass locally and in CI (`48851832467` green; `48851832474` `linux-x64` & `windows-x64` green). | Maintain 100% green |
| Flutter Desktop UI visual rendering | **Automated in CI (pending first run)** | `app/test/golden_screenshots_test.dart` & `prism-flutter-ui-screenshots` CI upload added; next Flutter CI run will emit 9 PNGs (`1440×900` + `420×860`) for visual defect audit. | **M1** |
| Real CI artifact end-to-end smoke test | **Partial (SHA-256 + ELF verified)** | Ubuntu 24.04 CI binary needs `GLIBC_2.38` (Debian 12 sandbox has older glibc); full runtime smoke runs on CI + locally compiled `./daemon/prismd`. | **M1** |
| Full Chromium M159 & Gecko 159 builds | **Workflow ready** | Complete one uninterrupted `build-native-engines.yml` run across Linux/Windows/macOS and verify Drive upload + binary smoke test. | **M2** |

---

## 3. Disciplined Milestones (Work Strictly in Order)

### Milestone M1 — Documentation Lock, Live Artifact Verification & Automated UI Screenshots
- [x] Lock project roadmap (`docs/ROADMAP.md`) and documentation index (`docs/INDEX.md`).
- [x] Eliminate hourly GitHub push churn: Teams 1, 2, and 4 commit locally only; Team 3 syncs to `main` at most **once every 24 hours** when zero CI runs are `in_progress`.
- [x] Verify Flutter Desktop `PrismApiClient` (144 static GET + POST action + parameterized routes) and 64/64 `dart:ffi` symbols live against `daemon/prismd` (`tools/tests/test_prismd_flutter_api_live_e2e.py`).
- [ ] Verify uninterrupted green CI across `linux-x64`, `windows-x64`, and `macos-arm64` on `build-native-prismd.yml` and `prism-ci.yml` (`prism-ci.yml` green on `48851832467`; `linux-x64` & `windows-x64` green on `48851832474`; awaiting clean `macos-arm64` runner slot).
- [x] Add automated Flutter widget/golden screenshot generation (`app/test/golden_screenshots_test.dart`) in `.github/workflows/build-prism-flutter-cpp20.yml` uploading PNGs of all primary Studio screens (Obsidian Dark + Crisp Light + Enterprise Workspaces + Command Palette + Mobile `420×860`).
- [ ] Download CI artifacts (`gh run download`), visually inspect every generated UI screenshot PNG, log concrete visual defects, and fix them in one clean batch.

### Milestone M2 — Uninterrupted Native Engine Builds (Chromium M159 & Gecko 159)
- [ ] Trigger and complete a clean, uninterrupted `build-native-engines.yml` run on `main` (Linux, Windows, macOS).
- [ ] Verify SHA-256 manifest aggregation (`SHA256SUMS.txt`) and `rclone` Google Drive artifact sync (`RCLONE_CONF`).
- [ ] Run end-to-end live launch verification: `prismd` -> `--prism-profile=<path>` -> native C++20 overlay active -> zero telemetry/DNS/WebRTC leaks (local C++20 `--prism-profile` loader, `socks5_auth.remote_dns`, and WebRTC SDP zero-leak suite verified in `engine/tests/test_profile_launch_verification.cc`; awaiting full Chromium/Gecko binary launch in CI).

### Milestone M3 — Live End-to-End Feature QA & Daemon Hardening
- [x] Audit and test every `prismd` API workflow end-to-end (profile lifecycle, encrypted vault lock/unlock/rotation, HTTP/SOCKS5 relay chain, snapshot create/diff/restore, audit ledger hash-chain verification) — verified via `tools/tests/test_prismd_m3_workflow_qa.py`.
- [x] Expand standalone `daemon/tests/` coverage for error paths (`daemon/tests/test_m3_core_error_paths.cc`: `crypto_vault`, `audit_ledger`, `rate_limiter`) and verify 0 MSVC `constexpr`+`<cmath>` hazards across `daemon/src/`.
- [x] Verify Android Kotlin and iOS Swift companion clients against live `prismd` contract schemas — all 149 endpoints verified live via `tools/tests/test_prismd_mobile_companion_live_e2e.py`.

### Milestone M4 — `v0.1.0-beta.1` Release Readiness
- [ ] Pass all 6 QA gates, extended engine stress tests (`test-extended`), Flutter widget/golden tests, and live CI artifact smoke tests with zero known visual or functional blockers.
- [ ] Cut signed/checksummed `v0.1.0-beta.1` release package and clean release notes.

---

## 4. Team Operating Policy (Strict 24-Hour Single-Sync Rules)

1. **Team 1 — Local Core Engine Wave (every ~6h, `:10`)**: Works strictly on unchecked Engine/C-ABI/Stress items in `docs/ROADMAP.md`. Commits locally only. **Never** calls `gh`, pushes to GitHub, or bumps `VERSION`.
2. **Team 2 — Local Daemon & Vault Wave (every ~6h, `2:20 / 8:20 / 14:20 / 20:20`)**: Works strictly on unchecked Daemon/Vault/Proxy/Capture items under the 8-subsystem `daemon/src/` layout. Commits locally only. **Never** calls `gh`, pushes to GitHub, or bumps `VERSION`.
3. **Team 4 — Local Flutter UI, Mobile Companion & Docs Wave (twice daily, `4:35 AM / 4:35 PM`)**: Maintains Flutter Desktop (`app/`), `dart:ffi` parity, golden screenshot tests, Android Kotlin / iOS Swift companion contracts, and `docs/`. Commits locally only. **Never** calls `gh`, pushes to GitHub, or bumps `VERSION`.
4. **Team 5 — Daily GitHub CI Log Auditor & Local Auto-Fixer (once daily, ~12:30 PM IST)**: Audits all recent GitHub Actions runs across every workflow, extracts `--log-failed` root causes, verifies Google Drive & Flutter artifacts, and commits verified local fixes without extra push churn.
5. **Team 3 — Daily Audit, CI Check & Single GitHub Sync Wave (once daily, ~10:30 PM IST)**: The **only** team allowed to call `gh api`. Runs full local pre-sync verification, inspects previous CI logs/artifacts, performs **one** batched `gh api` sync to `main` per 24 hours, and delivers a concise daily progress report.
