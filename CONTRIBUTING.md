# Contributing to Prism Browser

**Repository:** [https://github.com/riseofjambudvipa/Prism-browser](https://github.com/riseofjambudvipa/Prism-browser)

Before opening a pull request, read [`AGENTS.md`](./AGENTS.md) — every architectural, licensing, and clean-room rule is enforced in CI for the locked `v0.1.0` stack.

## 1. Locked Architecture & Scope (`v0.1.0`)

Prism Browser uses a permanently locked **2-Layer Native Architecture** (zero stack churn):

- **Layer 1 — Native Anti-Detect Engine (`engine/` — C++20):** 35 C++20 overlay modules under `engine/src_overlay/prism/`, native unified-diff patches for Chromium (`M144–M159`) and Firefox/Gecko (`159`), and the C-ABI shared library (`engine/ffi/libprism_engine.so` / `.dylib` / `.dll`, 64 exported symbols).
- **Layer 2A — Native Local Control Plane Daemon (`daemon/` → `prismd` — C++20):** Single native C++20 binary linked directly against `engine/src_overlay/prism/` and OpenSSL (`-lcrypto`), with loopback `127.0.0.1:17777` HTTP/1.1 API, AES-256-GCM vault, SHA-256 `AuditLedger`, local proxy relay, and `EngineRegistry`.
- **Layer 2B — Cross-Platform Profile Manager UI (`app/` — Flutter/Dart):** Desktop (`windows/`, `linux/`, `macos/`) and Mobile (`android/`, plus `ios/` Companion App only). Do not add `app/web/`.
- **Developer & CI Tooling (`tools/` — Python 3.10+ Dev/CI only):** Build orchestration, patch/corpus validators, QA audits, SBOM/coverage generators, and E2E tests. End users never require Python at runtime.

## 2. Non-Negotiable Contribution Rules

1. **Clean-Room Dual License (`MIT OR Apache-2.0`):** All contributions must be 100% original clean-room code dual-licensed under `MIT OR Apache-2.0`. Never paste code from copyleft repositories or introduce proprietary DRM binaries or flags.
2. **Zero JavaScript Fingerprint Injection:** All anti-detect spoofing must live natively in C++20 inside `engine/`. Never add spoofing browser extensions, preload scripts, or stock-browser emulation workarounds.
3. **Zero Stock-Browser Faking:** `EngineRegistry` verifies SHA-256 digests of registered Prism-patched Chromium/Gecko binaries and must fail explicitly (`EngineNotInstalledError`) when no verified patched engine is installed.
4. **Strict C++20 Compilation:** All engine and daemon C++20 code must compile cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
5. **Security Perimeter Preservation:** Do not weaken loopback-only binding, anti-DNS-rebinding `Host` checks, anti-CSRF `Sec-Fetch-Site` checks, OpenSSL AES-256-GCM vault encryption, or SHA-256 `AuditLedger` hash-chaining.
6. **Honest SemVer:** Keep version metadata aligned with honest pre-release progression toward `v0.1.0`.

## 3. Build & Verification Commands

Run all three verification commands from the repository root before submitting a pull request:

```bash
# 1. Build the C-ABI shared library (35 C++20 modules -> engine/ffi/libprism_engine.so)
make -C engine/ffi all

# 2. Build the native C++20 daemon (daemon/prismd) and run --self-test
make -C daemon test

# 3. Run all six unified repository verification gates (patch series, capture corpus,
#    QA & clean-room audit, coverage matrix, SBOM, and Python unittest suite)
python3 tools/run_all_checks.py
```

All three commands must exit with code `0` (`"status": "PASS"` from `tools/run_all_checks.py`).

## 4. Pull Request Checklist

- Changes stay strictly within the locked C++20 (`engine/`, `daemon/`), Flutter/Dart (`app/`), and Dev/CI (`tools/`, `corpus/`, `docs/`) boundaries.
- New C++20 files include the SPDX header (`SPDX-License-Identifier: MIT OR Apache-2.0`) and compile warning-free under `-Werror`.
- `make -C engine/ffi all`, `make -C daemon test`, and `python3 tools/run_all_checks.py` all pass cleanly.
- Security-sensitive changes are documented in [`SECURITY.md`](./SECURITY.md) when applicable.
