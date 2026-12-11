# Prism Browser (`v0.1.0-alpha.90`)

**Official Repository:** [https://github.com/riseofjambudvipa/Prism-browser](https://github.com/riseofjambudvipa/Prism-browser)

Clean-room, open-source (**MIT OR Apache-2.0**) Anti-Detect Browser built on a permanently locked **2-Layer Native C++20 + Flutter Architecture**, with **zero JavaScript fingerprint injection**, **zero Python end-user runtime**, and **zero `app/web/` target**.

> **Agent & Contributor Contract:** See [`AGENTS.md`](./AGENTS.md) (and [`GEMINI.md`](./GEMINI.md) for Gemini agents) and [`CHANGELOG.md`](./CHANGELOG.md) for `v0.1.0-alpha.90` release history and verified metrics.

## Architecture

1. **Layer 1 — Native Anti-Detect Browser Engine (`engine/`) — C++20**
   - **35 Standalone C++20 Modules** (`engine/src_overlay/prism/`, **23,785 lines**), compiled with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`, verified with expanded adversarial stress and memory/latency tests.
   - **8 Applyable Native C++ Unified-Diff Patches (Verified)**: **5 Chromium M159** (`engine/chromium_patches/`) + **3 Gecko 159** (`engine/gecko_patches/`), generated from exact upstream anchors and applied in CI to the pinned revisions (`Chromium 159.0.8131.1`, `Firefox FIREFOX_159_0_RELEASE`) by `tools/verify_engine_patch_apply.py`. The historical **1,665** patch files (`835` Chromium + `830` Gecko, `0001`-`0835` / `0001`-`0830`) are preserved as non-applyable design specifications under each `design/` directory; they never matched upstream line numbers and are not part of the build.
   - **Compiled C-ABI Shared Library** (`engine/ffi/libprism_engine.so` / `.dylib` / `.dll`) exporting **64 `prism_*` C-ABI symbols** (including Waves 33–34 `prism_webgpu_clamp_vertex_buffer_array_stride`, `prism_quic_bucket_path_challenge_padding_bytes`, `prism_webgl2_clamp_max_uniform_block_size_bytes`, and `prism_wasm_clamp_multi_memory_count`) consumed directly by Flutter (`dart:ffi`) and `prismd`.
   - **Real Engine Targets**: Desktop (Windows x64, Linux x64, macOS arm64) and Android (custom Chromium/GeckoView).

2. **Layer 2A — Standalone Native Local Daemon (`daemon/prismd`) — C++20**
   - Single compiled C++20 binary (**177** native C++20 components across **352** source files / **40,170** lines, **136** standalone C++20 daemon unit test suites `test_prismd_*.cc`) linking directly against `engine/src_overlay/prism/` and OpenSSL `libcrypto` (PBKDF2-HMAC-SHA256 + AES-256-GCM), with **zero Python runtime dependency** for end users.
   - Strict `127.0.0.1` loopback HTTP/1.1 Control Plane (`/api/v1/*`) with anti-DNS-rebinding `Host` validation and anti-CSRF `Sec-Fetch-Site` enforcement.
   - Includes crash-safe atomic `fsync` + `rename` profile storage, hardened `proxy_relay`, `process_launcher`, `audit_ledger`, and `rate_limiter`, local HTTP/SOCKS5 auth proxy relay, SHA-256 `EngineRegistry` (refuses to fake anti-detect on stock browsers), E2EE vault/sync, signed snapshots, launch policy engine, fleet collision auditor, RFC 6238 TOTP, isolated profile cloning, Netscape cookie parser, live runtime stats, and **63** loopback privacy endpoints including `GET /api/v1/privacy/webgl2-uniform-block-guard` and `GET /api/v1/privacy/wasm-multi-memory-fpi-audit`.

3. **Layer 2B — Cross-Platform Profile Manager (`app/`) — Flutter (Dart)**
   - **Desktop**: Windows, Linux, and macOS (`dart:ffi` → `libprism_engine` with all **64** C-ABI symbols synced in `prism_engine_ffi.dart`, `prism_native_bridge.dart`, and `NativeEngineScreen` + loopback HTTP → `prismd`, **25** Dart files across **14** screens).
   - **Mobile**: Android Kotlin (`PrismVpnBridge` + custom container launcher) and **iOS Swift Companion** (`PrismDaemonCompanionClient` profile and vault companion; strictly respects Apple WebKit platform rules and never claims patched Chromium/Gecko on iOS), synced to `v0.1.0-alpha.90` with full companion contract parity across Desktop, Android, and iOS.
   - **Zero `app/web/`**: No browser-in-a-tab web target.

4. **Real-Device Corpus & Dev/CI Tooling (`corpus/` + `tools/`)**
   - **410 Real-Device Physical Captures** (`tools/capture/samples/`, `410/410 PASS`: `linux` 119, `windows` 107, `android` 100, `macos` 84) validated against `tools/capture/prism_capture_schema.json`, alongside **44 OS-coherent hardware anchors** (`corpus/anchors/`).
   - Python 3.10+ in `tools/` is strictly for Dev/CI build orchestration, corpus/patch verification, security audits, and E2E test suites — never required by end users.

## Non-Negotiable Principles

- **Zero JavaScript Injection**: No MV3 spoofing extensions, no CDP preload scripts, and no stock-browser emulation. All fingerprint coherence lives natively in C++20 inside `engine/`.
- **Zero Stock-Browser Faking**: `EngineRegistry` verifies SHA-256 digests of Prism-patched Chromium/Gecko binaries and fails explicitly if no verified patched binary is installed.
- **Zero Python End-User Runtime**: End users run only native compiled binaries (`prismd`, `libprism_engine`, patched browser engine, and Flutter app).
- **Zero `app/web/`**: Anti-detect isolation cannot run inside another browser tab.
- **100% Clean-Room Permissive License**: Dual-licensed under **`MIT OR Apache-2.0`** ([`LICENSE`](./LICENSE)), with zero copyleft code and zero proprietary DRM binaries.

## Quick Start (Build & Test)

Prerequisites for building from source: a C++20 compiler (`g++` or `clang++`), OpenSSL development headers (`libcrypto`), `make` (or `cmake`), and Python 3.10+ for Dev/CI test suites.

```bash
# 1. Build the native C++20 C-ABI shared library (35 modules, 64 exported prism_* symbols)
make -C engine/ffi all

# 2. Build the standalone C++20 daemon (`daemon/prismd`) and run its native self-test
make -C daemon test

# 3. Run the Dev/CI verification and live E2E test suite
python3 -m unittest discover -s tools/tests
```

To run the local Control Plane daemon manually:

```bash
./daemon/prismd --host 127.0.0.1 --port 17777 --data-dir ~/.prism-browser
```

### Windows (x64) quick start

Prerequisites: [MSYS2](https://www.msys2.org/) with the UCRT64 toolchain (`gcc`, `make`, `openssl`) and Flutter 3.24+.

```powershell
# One-shot build: prism_engine.dll + prismd.exe + self-test + Flutter Windows app
.\tools\windows\build_all.ps1

# Native binaries only
.\tools\windows\build_all.ps1 -NativeOnly

# Build and launch the Studio app
.\tools\windows\build_all.ps1 -Run
```

Artifacts: `engine/ffi/prism_engine.dll`, `daemon/prismd.exe`, and `app\build\windows\x64\runner\Release\prism_studio.exe`.
Both native binaries statically link the GCC/OpenSSL runtime, so they run without extra DLLs on `PATH`.

Cross-platform CMake builds for Windows, Linux, and macOS are documented in [`docs/CROSS_PLATFORM_BUILD.md`](./docs/CROSS_PLATFORM_BUILD.md).

## Repository Layout

```text
prism-browser/
├── AGENTS.md           # Permanent engineering contract for contributors and AI agents
├── GEMINI.md           # Entrypoint shortcut for Gemini agents -> AGENTS.md
├── LICENSE             # Dual MIT OR Apache-2.0
├── README.md           # Project overview & quick start
├── CHANGELOG.md        # Honest SemVer changelog
├── SECURITY.md         # Security disclosure policy
├── CONTRIBUTING.md     # Contribution guidelines
├── engine/             # 35 C++20 modules (23,785 lines), 8 verified applyable patches (835+830 design specs archived), 64-symbol C-ABI library
├── daemon/             # Standalone C++20 `prismd` (177 components, 136 C++20 unit suites), Proxy Relay, Vault & Sync
├── app/                # Flutter Desktop (25 Dart files, 14 screens, 0 app/web/) + Mobile (Android Kotlin / iOS Swift Companion)
├── corpus/             # 44 OS-coherent hardware anchors + corpus validator
├── tools/              # Dev/CI scripts, 410 real-device captures, audits & unittest suite
├── .github/workflows/  # CI workflows for C++20 engine, prismd, Flutter & engine builds
└── docs/               # Architecture, build guides, API reference, release notes, mobile & security docs
```

## Documentation

- [`CHANGELOG.md`](./CHANGELOG.md) — Verified `v0.1.0-alpha.90` release history and metrics
- [`docs/ENGINE_DEEP_RESEARCH_WAVE33.md`](./docs/ENGINE_DEEP_RESEARCH_WAVE33.md) & [`docs/ENGINE_DEEP_RESEARCH_WAVE34.md`](./docs/ENGINE_DEEP_RESEARCH_WAVE34.md) — Waves 33–34 dual-engine deep research notes
- [`docs/BUILD_GUIDE.md`](./docs/BUILD_GUIDE.md) & [`docs/CROSS_PLATFORM_BUILD.md`](./docs/CROSS_PLATFORM_BUILD.md) — Engine, `prismd`, and Flutter build instructions
- [`docs/PRISMD_API_REFERENCE.md`](./docs/PRISMD_API_REFERENCE.md) — Loopback HTTP/1.1 Control Plane API (`/api/v1/*`)
- [`docs/MOBILE_ARCHITECTURE.md`](./docs/MOBILE_ARCHITECTURE.md) — Android container & iOS Companion architecture
- [`docs/REAL_DEVICE_FIDELITY_SPEC.md`](./docs/REAL_DEVICE_FIDELITY_SPEC.md) — Real-device capture schema & hardware anchor coherence
- [`docs/SECURITY_AND_COMPLIANCE.md`](./docs/SECURITY_AND_COMPLIANCE.md) — Loopback perimeter, clean-room guarantees & audit gates
- [`docs/TROUBLESHOOTING.md`](./docs/TROUBLESHOOTING.md) — Common build and runtime diagnostics

## License

Dual-licensed under **MIT OR Apache-2.0**. See [`LICENSE`](./LICENSE) for details.
