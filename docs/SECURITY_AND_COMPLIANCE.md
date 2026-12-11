# Security & Clean-Room Compliance (`v0.0.1-alpha-b12`)

## 1. Zero JavaScript Injection Policy

Prism Browser forbids JavaScript-based fingerprint spoofing (MV3 spoofing extensions such as spoofing extensions, CDP preload script injection, and CDP `Emulation.*` faking on stock Chrome). All anti-detect behavior is enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` across 35 C++20 modules and the verified native integration series (5 Chromium M159 + 3 Gecko 159 patches, re-applied to the pinned upstream revisions in CI by `tools/verify_engine_patch_apply.py`). The historical 835/830 design-spec patches are archived under each engine's `design/` directory and are not part of the build.

## 2. Honest Engine & Architecture Integrity

- **SHA-256 `EngineRegistry`**: Verifies the SHA-256 digest of every registered Prism-patched Chromium or Gecko binary before launch. Tampered or missing binaries fail explicitly (`EngineNotInstalledError`) instead of silently falling back to unpatched stock Chrome.
- **Zip-Slip Protection**: Archive installs reject path-traversal payloads, symlinks, hardlinks, and device nodes (`ArchiveSecurityError`).
- **Honest Platform Boundaries**: `flutter_studio/web/` (fake browser-in-a-tab target) and unrequested `desktop/` Tauri directories are forbidden and verified absent.
- **Mobile Isolation**:
  - **Android**: Per-profile `--prism-profile` directories and VPN routing via `PrismContainerBridge.kt` and `PrismVpnService.kt`.
  - **iOS Companion**: Per-profile `WKWebsiteDataStore` containers and `NEProxySettings` / iOS 17+ `ProxyConfiguration` routing via `PrismNetworkBridge.swift`, with no claims of custom WebKit-bypassing C++ engines.

## 3. Control Plane Perimeter, Vault & Zero-Knowledge E2EE Sync

- **Loopback Isolation**: Control plane binds to `127.0.0.1`, blocks non-loopback `Host` headers (HTTP 403 against DNS rebinding), and blocks `Sec-Fetch-Site: cross-site` requests (HTTP 403 against CSRF).
- **Proxy Auth Relay**: Local `127.0.0.1` HTTP/SOCKS5 relay injects upstream proxy credentials without leaking them to browser extensions or command lines.
- **Vault & TOTP**: Profile secrets and Netscape cookies are encrypted at rest; RFC 6238 TOTP codes are generated locally.
- **Zero-Knowledge E2EE Sync (`prism_app/sync_engine.py` + `sync_server_v1/server.py`)**:
  - **KDF**: PBKDF2-HMAC-SHA256 with at least 200,000 iterations and a fresh 16-byte random salt per envelope, deriving independent 32-byte encryption and 32-byte MAC keys.
  - **Authenticated Encryption**: `zlib` compression + SHA-256 CTR-mode keystream (16-byte random nonce) + Encrypt-then-MAC HMAC-SHA256 covering canonical header metadata, AAD (`profile_id`, `device_id`, `lamport`), and ciphertext.
  - **Constant-Time Verification**: `hmac.compare_digest` rejects wrong passphrases, modified headers/AAD, or tampered ciphertext before decryption or decompression (`SyncAuthenticationError`).
  - **Standalone Sync Server (`sync_server_v1/server.py`)**: Stores and serves strictly opaque encrypted byte blobs in SQLite WAL mode with constant-time Bearer token auth (`PRISM_SYNC_TOKEN`) and monotonic fencing-token locks; passphrases and plaintext profiles never leave client devices.

## 4. Clean-Room Licensing & Automated Audit Gate

- Dual-licensed under **MIT OR Apache-2.0**.
- Zero copyleft source code and zero proprietary DRM binaries, flags, or references across all source files and build configs.
- Enforced continuously by:
  - `python3 scripts/security_audit_b06.py` — Standalone zero-dependency JSON security & architecture audit covering zero JS injection, zero copyleft/DRM strings, architecture hygiene, Chromium/Gecko patch series integrity, `libprism_engine.so` C-ABI symbol verification, and 20-anchor hardware corpus validation.
  - `.github/workflows/build-native-engines.yml` — Pre-flight policy gate verifying zero proprietary DRM/codec flags across GN args and `mozconfig.linux-x64` before native Chromium M159 and Gecko 159 builds.
  - `python3 corpus/validate_corpus.py` — Verifies all 20 hardware anchors report 0 contradictions.
  - `python3 -m unittest tests/test_prism_v0_e2e.py -v` — Full E2E, C++20 `-Werror`, FFI, sync, and compliance gate run in `.github/workflows/build-prism-flutter-cpp20.yml`.
