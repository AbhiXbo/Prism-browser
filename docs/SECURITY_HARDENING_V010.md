<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser v0.1.0-alpha.21 — Security Hardening Controls

This document specifies the security controls implemented in Prism Browser `v0.1.0-alpha.21` (`prismd` native C++20 control-plane daemon and native C++20 engine boundary). All controls below are grounded directly in the `v0.1.0-alpha.21` source tree and licensed under `MIT OR Apache-2.0`.

## 1. Loopback Control-Plane Perimeter

The local control-plane daemon (`prismd`, `daemon/src/http_server.h`, `daemon/src/http_server.cc`, `daemon/src/rate_limiter.h`, `daemon/src/rate_limiter.cc`) enforces four defense-in-depth layers before dispatching any `/api/v1/*` route:

- **Loopback-Only Bind Isolation (`127.0.0.1`)**: `HttpServer::Start()` refuses to start if the configured bind host is anything other than `127.0.0.1` or `localhost`, and binds the IPv4 TCP listening socket strictly to `127.0.0.1` (`inet_pton(AF_INET, "127.0.0.1", ...)`, default port `17777`, `listen` backlog `64`). Incoming requests are capped at `524,288` bytes (512 KiB) to bound per-connection memory.
- **Anti-DNS-Rebinding `Host` Header Validation (`403 Forbidden`)**: `HttpServer::HandleClient()` validates any present `Host` header through `IsAllowedLoopbackHost()`, normalizing whitespace/case and stripping an optional `:port` suffix. Only `127.0.0.1`, `localhost`, and `[::1]` are accepted; any other host value is rejected immediately with `403 Forbidden` (`{"error":"DNS-rebinding Host header blocked"}`).
- **Anti-CSRF `Sec-Fetch-Site` Rejection (`403 Forbidden`)**: Requests carrying `Sec-Fetch-Site: cross-site` (matched case-insensitively) are rejected before route execution with `403 Forbidden` (`{"error":"Cross-site CSRF request blocked"}`).
- **Sliding-Window `LoopbackRateLimiter` (`429 Too Many Requests`)**: `LoopbackRateLimiter` tracks per-bucket request timestamps in a mutex-guarded `std::unordered_map<std::string, std::deque<int64_t>>` using monotonic `std::chrono::steady_clock` milliseconds. `HttpServer` enforces `500` requests per `1,000 ms` sliding window per `METHOD:path` bucket (class default: `200` per `1,000 ms`) and prunes expired buckets automatically once the map reaches `1,024` entries. Exceeding the window returns `429 Too Many Requests` (`{"error":"Loopback rate limit exceeded"}`).

## 2. Zero-Knowledge AES-256-GCM Vault & Authenticated E2EE Sync Bundles

Cryptographic vault operations and encrypted profile synchronization (`daemon/src/crypto_vault.h`, `daemon/src/crypto_vault.cc`, `daemon/src/sync_bundle.h`, `daemon/src/sync_bundle.cc`) use OpenSSL EVP primitives with zero plaintext key storage:

- **Key Derivation & AEAD Cipher**: `EncryptAes256Gcm()` generates a fresh 16-byte (128-bit) salt and 12-byte (96-bit) IV via `RAND_bytes`, derives a 32-byte (256-bit) encryption key using `PKCS5_PBKDF2_HMAC` with `EVP_sha256()` at **200,000 iterations**, and encrypts with `EVP_aes_256_gcm()`, extracting a 16-byte (128-bit) GCM authentication tag (`EVP_CTRL_GCM_GET_TAG`). Empty passphrases are rejected.
- **Authenticated Decryption**: `DecryptAes256Gcm()` validates exact hex-decoded lengths (`salt = 16 B`, `iv = 12 B`, `tag = 16 B`), re-derives the 256-bit key with PBKDF2-HMAC-SHA256 (200,000 iterations), sets the expected tag (`EVP_CTRL_GCM_SET_TAG`), and verifies integrity during `EVP_DecryptFinal_ex()`. Any wrong passphrase or ciphertext/tag modification returns `std::nullopt`.
- **Vault API**: `POST /api/v1/vault/encrypt` returns the hex-encoded `EncryptedEnvelope` (`salt_hex`, `iv_hex`, `tag_hex`, `ciphertext_hex`) along with algorithm metadata (`AES-256-GCM`, `PBKDF2-HMAC-SHA256`, `200000` iterations); `POST /api/v1/vault/decrypt` returns `401 Unauthorized` on authentication or decryption failure.
- **Authenticated E2EE Sync Bundles**: `ExportEncryptedProfiles()` (`POST /api/v1/profiles/export-encrypted`) serializes active profiles (`name|anchor_id|engine_flavor` with delimiter/newline sanitization) and wraps the full payload in `EncryptAes256Gcm()`. `ImportEncryptedProfiles()` (`POST /api/v1/profiles/import-encrypted`) verifies the GCM tag before parsing, validates every record (`chromium` or `gecko`, non-empty `name` and `anchor_id`) before committing any profile to `ProfileStore`, and returns `401 Unauthorized` on invalid passphrases, tampered envelopes, or malformed records.

## 3. Tamper-Evident SHA-256 `AuditLedger`, Export Manifest Verification & Atomic Persistence

Security-relevant daemon events (`profile.create`, `profile.clone`, `profile.snapshot`, `engine.register`) are recorded in a hash-chained ledger (`daemon/src/audit_ledger.h`, `daemon/src/audit_ledger.cc`, `daemon/src/audit_query.h`, `daemon/src/audit_query.cc`), exportable state is summarized via deterministic SHA-256 manifests (`daemon/src/export_manifest.h`, `daemon/src/export_manifest.cc`), and persistent state files (`audit_ledger.log`, `profiles.wal.tsv`, `engines.wal.tsv`) use crash-safe atomic writes (`daemon/src/audit_ledger.cc`, `daemon/src/profile_store.cc`):

- **SHA-256 Hash Chain**: Each `AuditEntry` records `seq`, `timestamp_utc` (ISO-8601 UTC), `event`, `detail`, `prev_hash`, and `hash`. Control characters (`\t`, `\n`, `\r`) are sanitized to spaces prior to hashing and serialization. Entry `1` anchors to `prev_hash = "GENESIS"`, and every entry digest is computed as:
  `SHA-256(prev_hash + "|" + seq + "|" + timestamp_utc + "|" + event + "|" + detail)`.
- **Chain Verification (`409 Conflict` on Tampering)**: `AuditLedger::VerifyChain()` rejects previously detected load corruption, re-parses `<data_dir>/audit_ledger.log` from disk, verifies entry-count parity against in-memory state, and recomputes every sequential `seq`, `prev_hash`, and SHA-256 digest across both on-disk and in-memory chains. `GET /api/v1/audit-logs/verify` returns `200 OK` when intact and `409 Conflict` (`{"chain_valid":false,...}`) on any chain verification failure. Chain status is also exposed via `GET /api/v1/audit-logs`, `GET /api/v1/audit-logs/summary`, `GET /api/v1/diagnostics`, and `GET /api/v1/stats`.
- **Audit Event Prefix Search (`GET /api/v1/audit-logs/search`)**: `FilterAuditByEvent()` (`daemon/src/audit_query.cc`) filters the hash-chained ledger by case-insensitive ASCII event prefix (`?event=<prefix>`), returning up to `100` trailing matching entries (`seq`, `timestamp_utc`, `event`, `detail`, and SHA-256 `hash`) with `200 OK` (`{"count":...,"entries":[...]}`) for targeted incident triage without mutating ledger state.
- **Deterministic SHA-256 Export Manifest Verification (`GET /api/v1/export/manifest`)**: `BuildExportManifest()` (`daemon/src/export_manifest.cc`) produces a reproducible `prism-export-v1` manifest (`profile_count`, `snapshot_count`, `capture_count`, and 64-hex `manifest_sha256`). Before hashing with `Sha256Hex()`, it lexicographically sorts all profile IDs and device capture IDs and serializes a canonical newline-delimited payload so clients and offline verifiers can detect drift or tampering across exported fleet state.
- **Atomic `fsync` + `rename` Persistence**: `AuditLedger::PersistLocked()` and `ProfileStore::PersistLocked()` write serialized state to a sibling `.tmp` file created with owner-only `0600` permissions (`O_WRONLY | O_CREAT | O_TRUNC, 0600`), flush file contents to storage with `fsync(fd)` before closing, and atomically replace the target via `std::filesystem::rename(tmp, target)`. `AuditLedger`'s `AtomicWriteFile()` additionally retries `EINTR` writes, removes `.tmp` and rolls back the in-memory entry on persistence failure, and calls `fsync()` on the parent directory (`O_RDONLY | O_DIRECTORY`) to ensure rename durability.

## 4. SHA-256 Verified `EngineRegistry`, Binary-Integrity Gate & Zero JS Injection Invariant

Prism Browser enforces a strict native-only execution boundary (`daemon/src/profile_store.cc`, `daemon/src/process_launcher.cc`, `daemon/src/engine_manifest.h`, `daemon/src/http_server.cc`, `AGENTS.md`):

- **SHA-256 `EngineRegistry`**: `ProfileStore::RegisterEngine()` (`POST /api/v1/engines/register`) accepts only `chromium` or `gecko` engine flavors reporting at least `35` compiled C++20 overlay modules (`prism_engine_module_count()`), computes the binary's 64-character SHA-256 hex digest via streaming `Sha256FileHex()` (16 KiB buffer), persists the manifest in `engines.wal.tsv`, and appends an `engine.register` audit entry. `ProfileStore::VerifyEngineIntegrity()` re-hashes the on-disk binary against the stored digest; `GET /api/v1/engines/status`, `GET /api/v1/engines/verify-all` (`VerifyAllRegisteredEngines()`), and `GET /api/v1/diagnostics` report integrity state and flag tampered binaries (`stock_chrome_faking: false`).
- **Strict Binary-Integrity Launch Gate (`409 Conflict`)**: Before spawning a browser process, `ProcessLauncher::LaunchProfile()` requires a registered engine matching `profile.engine_flavor` that passes `store.VerifyEngineIntegrity()` and is executable (`access(..., X_OK)`). If no verified custom Prism engine binary is installed—or if a registered binary has been altered or removed—launch is refused (bypassed only when `PRISM_ALLOW_TEST_BINARY=1` is explicitly set for E2E test harnesses), and `POST /api/v1/profiles/<id>/launch` returns `409 Conflict`. Pre-launch readiness is also checkable via `POST /api/v1/profiles/<id>/policy-check`.
- **Zero JavaScript Runtime Injection Invariant**: All anti-detect and hardware-consistency controls are implemented natively in the 35 C++20 engine overlay modules (`engine/src_overlay/prism/`) and native Chromium/Gecko patches—never via browser extensions, runtime script injection, or stock-browser faking. `GET /api/v1/health` explicitly attests `"native_cpp_only":true,"js_injection":false,"python_runtime_required":false`, and `ProcessLauncher::LaunchProfile()` writes `"js_injection":false` into each profile's isolated `prism_profile.json`, launching verified binaries with `--prism-profile=<path>` and an isolated `--user-data-dir=<path>`.

## 5. Native C++20 Unit Verification Suites (13 Daemon + 3 Engine)

Security controls and cryptographic/boundary invariants are continuously verified by **16 standalone native C++20 unit suites** compiled under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread`:

- **13 C++20 Daemon Unit Suites (`daemon/tests/Makefile`)**: Standalone native binaries verifying AES-256-GCM vault & E2EE sync, SHA-256 `AuditLedger` chaining/tamper detection and `GET /api/v1/audit-logs/search` prefix filtering, deterministic SHA-256 export manifest & profile bundle digests, `LoopbackRateLimiter` sliding-window bounds, SHA-256 `EngineRegistry` verification, collision auditing, RFC 6238 TOTP, snapshots, proxy relays, captures, tags, and fleet validation.
- **3 C++20 Engine Unit Suites (`engine/tests/Makefile`)**: Standalone native binaries linked against `libprism_engine` (`test_prism_cpp20_overlay_modules`, `test_prism_cpp20_adversarial_stress`, and `test_prism_cpp20_memory_and_latency`) verifying all 35 C++20 overlay modules, multi-threaded C-ABI adversarial stress safety, and memory/latency bounds.

## Control Verification Summary

| Security Control | Primary Implementation | Failure / Enforcement Status |
| :--- | :--- | :--- |
| Loopback-only bind (`127.0.0.1`) | `HttpServer::Start()` (`daemon/src/http_server.cc`) | Startup refused (`false`) |
| Anti-DNS-rebinding `Host` check | `IsAllowedLoopbackHost()` (`daemon/src/http_server.cc`) | HTTP `403 Forbidden` |
| Anti-CSRF `Sec-Fetch-Site` check | `HttpServer::HandleClient()` (`daemon/src/http_server.cc`) | HTTP `403 Forbidden` |
| Sliding-window rate limit (`500 req / 1000 ms`) | `LoopbackRateLimiter` (`daemon/src/rate_limiter.cc`) | HTTP `429 Too Many Requests` |
| Zero-knowledge AES-256-GCM vault & E2EE sync | `crypto_vault.cc`, `sync_bundle.cc` | HTTP `401 Unauthorized` on auth/decrypt failure |
| SHA-256 hash-chained `AuditLedger` | `AuditLedger::VerifyChain()` (`daemon/src/audit_ledger.cc`) | HTTP `409 Conflict` (`GET /api/v1/audit-logs/verify`) |
| Audit event prefix search | `FilterAuditByEvent()` (`daemon/src/audit_query.cc`) | HTTP `200 OK` (`GET /api/v1/audit-logs/search?event=`) |
| Deterministic SHA-256 export manifest | `BuildExportManifest()` (`daemon/src/export_manifest.cc`) | `prism-export-v1` + 64-hex `manifest_sha256` (`GET /api/v1/export/manifest`) |
| Atomic `fsync` + `rename` persistence (`0600`) | `AtomicWriteFile()` (`audit_ledger.cc`, `profile_store.cc`) | Rollback + `.tmp` cleanup on I/O error |
| SHA-256 `EngineRegistry` launch gate | `ProcessLauncher::LaunchProfile()` (`process_launcher.cc`) | HTTP `409 Conflict` (`POST /api/v1/profiles/<id>/launch`) |
| Zero JS runtime injection invariant | `AGENTS.md`, `http_server.cc`, `process_launcher.cc` | `"js_injection":false`, `"native_cpp_only":true` |
| Native C++20 unit verification (13 daemon + 3 engine) | `daemon/tests/Makefile`, `engine/tests/Makefile` | Non-zero exit / `-Werror` compile failure gates CI |
