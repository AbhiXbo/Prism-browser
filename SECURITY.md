# Security Policy — Prism Browser

**Repository:** [https://github.com/riseofjambudvipa/Prism-browser](https://github.com/riseofjambudvipa/Prism-browser)

Prism Browser (`v0.1.0`) is designed around a native C++20 local control plane (`daemon/prismd`), a native C++20 anti-detect browser engine (`engine/`), and a Flutter desktop/mobile UI (`app/`). This document describes the security guarantees enforced in the codebase and how to report vulnerabilities.

## 1. Security Architecture & Guarantees

### Loopback-Only Control Plane, Anti-DNS-Rebinding & Anti-CSRF Guards
- **Strict Loopback Binding (`daemon/src/http_server.cc`, `daemon/src/proxy_relay.cc`):** `daemon/prismd` binds exclusively to `127.0.0.1` (default port `17777`) and refuses startup on any non-loopback address (`127.0.0.1` and `localhost` only). Local proxy relays likewise bind strictly to `127.0.0.1`.
- **Anti-DNS-Rebinding Guard:** Incoming HTTP requests with a `Host` header outside the loopback allowlist (`127.0.0.1`, `localhost`, `[::1]`, with optional port) are rejected immediately with `HTTP 403 Forbidden`.
- **Anti-CSRF Guard:** Incoming HTTP requests carrying `Sec-Fetch-Site: cross-site` are rejected immediately with `HTTP 403 Forbidden`.

### OpenSSL AES-256-GCM Cryptographic Vault
- **Authenticated Encryption (`daemon/src/crypto_vault.cc`, `daemon/src/sync_bundle.h`):** Profile secrets and encrypted backup/sync bundles are protected with OpenSSL `EVP_aes_256_gcm()` authenticated encryption.
- **Key Derivation & Per-Envelope Randomness:** Keys (256-bit) are derived per envelope via `PKCS5_PBKDF2_HMAC` using `EVP_sha256()` at **200,000 iterations** with a fresh cryptographically random (`RAND_bytes`) 128-bit (16-byte) salt, a 96-bit (12-byte) IV, and a 128-bit (16-byte) GCM authentication tag. Wrong passphrases or modified ciphertexts fail authentication and are rejected.

### Tamper-Evident SHA-256 `AuditLedger`
- **Hash-Chained Audit Trail (`daemon/src/audit_ledger.h`, `daemon/src/audit_ledger.cc`):** Control-plane events are recorded in a persistent SHA-256 hash-chained `AuditLedger` where each entry (`seq`, `timestamp_utc`, `event`, `detail`, `prev_hash`, `hash`) cryptographically links to its predecessor.
- **Chain Verification Endpoints:** `AuditLedger::VerifyChain()` validates the full chain from genesis through the latest entry. `GET /api/v1/audit-logs` reports `chain_valid` alongside recent entries, and `GET /api/v1/audit-logs/verify` returns `HTTP 200 OK` when intact or `HTTP 409 Conflict` if tampering or log corruption is detected.

### Engine Integrity & Clean-Room Boundaries
- **Verified Patched Binaries (`EngineRegistry`):** `EngineRegistry` checks SHA-256 digests of registered Prism-patched Chromium (`M144–M159`) and Firefox/Gecko (`159`) binaries and fails explicitly (`EngineNotInstalledError`) instead of silently falling back to unpatched stock browsers.
- **Native C++20 Enforcement:** All anti-detect behavior is compiled natively into `engine/` (zero JavaScript injection, zero Python runtime dependency for end users, zero `app/web/` target, and zero proprietary DRM binaries or flags).

## 2. Security Verification Commands

Contributors and auditors can independently verify the native build, cryptographic self-tests, loopback perimeter, and clean-room compliance gates from the repository root:

```bash
make -C engine/ffi all
make -C daemon test
python3 tools/run_all_checks.py
```

- `make -C engine/ffi all` compiles all 35 C++20 overlay modules into `engine/ffi/libprism_engine.so` with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
- `make -C daemon test` compiles `daemon/prismd` and executes `./prismd --self-test` (exercising OpenSSL AES-256-GCM encryption/decryption, wrong-passphrase and tamper rejection, and native engine checks).
- `python3 tools/run_all_checks.py` runs all six repository verification gates, including `tools/audit_repo_qa.py` (clean-room & governance audit), `tools/verify_patch_series.py`, `tools/generate_sbom.py`, and the Python E2E/unit test suite.

## 3. Supported Versions

Security fixes are applied to the active `v0.1.0` development line.

## 4. Reporting a Vulnerability

Please report suspected security vulnerabilities privately via **GitHub Security Advisories** rather than opening a public issue. Include:

1. Affected component (`engine/`, `daemon/`, `app/`, or `tools/`) and commit/version.
2. Clear reproduction steps or a minimal proof of concept.
3. Expected security invariant and observed behavior.

We will acknowledge receipt and coordinate a fix and disclosure timeline with the reporter.
