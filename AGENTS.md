# AGENTS.md — Prism Browser Permanent Engineering Contract

> **STOP AND READ FIRST.** This file is the single source of truth for all human contributors and AI coding agents (Gemini, Claude Code, Codex, Cursor, Copilot, Windsurf). Do **NOT** change the programming languages, architecture, or license without explicit written owner approval.

---

## 1. Permanently Locked Architecture (Zero Stack Churn)

Prism Browser is a **100% clean-room, open-source (`MIT OR Apache-2.0`)** anti-detect browser built on a strict **2-Layer Native Architecture**:

1. **Layer 1 — Native Anti-Detect Browser Engine (`engine/`) — C++20**:
   - 35 standalone C++20 modules (`engine/src_overlay/prism/`) compiling cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
   - Native C++ unified-diff patches for **Chromium (`M144–M159`)** (`engine/chromium_patches/`) and **Firefox/Gecko (`159`)** (`engine/gecko_patches/`).
   - Compiled C-ABI shared library (`engine/ffi/libprism_engine.so` / `.dylib` / `.dll`) consumed directly by Flutter (`dart:ffi`) and `prismd`.
   - **Real Engine Targets**: **Desktop (Windows x64, Linux x64, macOS arm64)** and **Android** (custom Chromium/GeckoView).

2. **Layer 2A — Native Local Control Plane Daemon (`daemon/` → `prismd`) — C++20**:
   - Single native compiled C++20 binary (`prismd`) with **zero Python runtime dependency** for end users.
   - Directly links `engine/src_overlay/prism/` C++20 modules (zero duplicate logic).
   - Provides: loopback `127.0.0.1:17777` HTTP/1.1 Control Plane API (`/api/v1/*`), atomic crash-safe profile store, local HTTP/SOCKS5 auth proxy relay, SHA-256 `EngineRegistry` (refuses to fake anti-detect on stock Chrome), E2EE vault/sync, and native `--prism-profile=<path/to/prism_profile.json>` process launcher.

3. **Layer 2B — Cross-Platform Profile Manager UI (`app/`) — Flutter (Dart)**:
   - **Desktop**: `windows/`, `linux/`, `macos/` (calls `prismd` over loopback HTTP + `libprism_engine` via `dart:ffi`).
   - **Mobile**: `android/` (Kotlin `PrismVpnBridge` + custom container launcher) and `ios/` (**Companion App only** — Apple restricts third-party C++ browser engines outside WebKit; never claim iOS runs patched Chromium/Gecko).
   - **Zero third-party Dart dependencies** in core profile manager unless explicitly approved.

4. **Developer & CI Tooling (`tools/`) — Python 3.10+ (Dev/CI Only)**:
   - Python is used **strictly** for build orchestration (`build_prism_chromium.py`, `build_prism_gecko.py`), hardware anchor corpus validation (`corpus/validate_corpus.py`), security/patch audits, and E2E test runners.
   - **End users NEVER need Python installed to run Prism Browser.**

---

## 2. Hard Non-Negotiable Rules (Never Violate)

1. **NO Stack Rewrites / NO Language Switching**: Never switch `app/` from Flutter to Tauri/Electron/React. Never move `daemon/` back to Python. Never delete working modules to "start over."
2. **NO Fake Web Browser Platform**: Never create `app/web/` or claim "Web" is an anti-detect browser platform. An anti-detect browser engine cannot run inside another browser tab.
3. **ZERO JavaScript Fingerprint Injection**: Strictly forbidden — no MV3 spoofing extensions, no CDP preload script injection, no CDP `Emulation.*` faking on stock Chrome. All spoofing MUST live natively in C++20 inside `engine/`.
4. **ZERO Stock-Browser Faking**: `EngineRegistry` MUST verify SHA-256 digests of Prism-patched Chromium/Gecko binaries and fail explicitly (`EngineNotInstalledError`) if no verified patched binary is installed.
5. **100% Clean-Room Permissive License (`MIT OR Apache-2.0`)**:
   - Zero copyleft source code (never copy code from copyleft repositories; clean-room re-implementation only).
   - Zero proprietary DRM binaries or references.
6. **Honest SemVer**: Use honest pre-release versions (`v0.0.1-alpha-*` → `v0.1.0`) — never inflate major versions.

---

## 3. Canonical Repository Layout

```text
prism-browser/
├── AGENTS.md           # This file — permanent engineering contract for all agents
├── GEMINI.md           # Shortcut entrypoint for Gemini CLI / Gemini agents -> AGENTS.md
├── LICENSE             # Dual MIT OR Apache-2.0
├── README.md           # Public GitHub overview & quickstart
├── CHANGELOG.md        # Honest SemVer changelog
├── engine/             # C++20 35-module overlay, Chromium/Gecko patches, C-ABI libprism_engine
├── daemon/             # Single native C++20 binary `prismd` (Control Plane, Proxy Relay, Vault, Sync)
├── app/                # Flutter Profile Manager (Windows, Linux, macOS, Android, iOS Companion)
├── corpus/             # OS-coherent real Hardware Anchor JSONs + validate_corpus.py
├── tools/              # Dev/CI scripts only (engine builders, patch verifier, security audit, E2E tests)
├── .github/workflows/  # CI for C++20 engine + prismd + Flutter Desktop/Mobile + Chromium/Gecko builds
└── docs/               # ARCHITECTURE.md, BUILD_GUIDE.md, API_REFERENCE.md, SECURITY.md, CONTRIBUTING.md
```

---

## 4. Verification Gates (Must Pass Before Any Release or Commit)

1. **C++20 Strict Compile**: All 35 `engine/src_overlay/prism/` modules, `libprism_engine.so`, and `daemon/prismd` compile cleanly with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
2. **Native Runtime & Stress Tests**: C++20 invariants + 8-thread C-ABI stress tests exit `0`.
3. **Patch & Corpus Integrity**: `tools/verify_patch_series.py` reports `0` missing/invalid/orphan patches; `corpus/validate_corpus.py` reports `0` contradictions.
4. **Loopback Security Perimeter**: `prismd` binds strictly to `127.0.0.1`, blocks non-loopback `Host` headers (HTTP 403 anti-DNS-rebinding), and blocks `Sec-Fetch-Site: cross-site` (HTTP 403 anti-CSRF).
5. **Zero-Violation Clean-Room Scan**: Zero JS-injection mechanisms, zero copyleft code, zero proprietary DRM, zero `app/web/`.
