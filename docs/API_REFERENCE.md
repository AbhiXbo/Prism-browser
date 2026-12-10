# Prism Browser API & C-ABI Reference (`v0.0.1-alpha-b12`)

## 1. Local Control Plane HTTP & SSE API (`http://127.0.0.1:17777`)

All requests enforce loopback `Host` validation (anti-DNS-rebinding) and reject `Sec-Fetch-Site: cross-site` (anti-CSRF).

| Method | Endpoint | Purpose |
| --- | --- | --- |
| `GET` | `/api/v1/health` | Daemon health, version, `native_cpp_only: true`, `js_injection: false` |
| `GET` | `/api/v1/stats` | Profile, proxy, and active process counts |
| `GET` | `/api/v1/anchors` | List all 20 OS-coherent real-hardware anchors (8 Windows, 6 macOS, 4 Linux, 2 Android) |
| `GET` | `/api/v1/engines/status` | Installed SHA-256 verified Chromium/Gecko binaries |
| `GET` | `/api/v1/profiles` | List active browser profiles |
| `POST` | `/api/v1/profiles` | Create a new profile from a hardware anchor |
| `DELETE` | `/api/v1/profiles/{id}` | Soft-delete a profile |
| `GET` | `/api/v1/profiles/{id}/engine-config` | Generate canonical `prism_profile.json` for native C++ engine |
| `POST` | `/api/v1/profiles/{id}/clone` | Clone an existing profile with fresh deterministic seeds |
| `POST` | `/api/v1/profiles/{id}/launch` | Launch profile using verified patched engine binary (`--prism-profile`) |
| `POST` | `/api/v1/profiles/{id}/stop` | Stop a running profile process |
| `POST` | `/api/v1/profiles/{id}/audit` | Run fingerprint contradiction audit on a profile |
| `GET` | `/api/v1/proxies` | List configured proxies |
| `POST` | `/api/v1/proxies/bulk-import` | Bulk-parse and import HTTP/SOCKS5 proxies |
| `DELETE` | `/api/v1/proxies/{id}` | Remove a proxy |
| `POST` | `/api/v1/migrate/preview` | Preview migration & auto-remediation from external profile formats |
| `POST` | `/api/v1/migrate/import` | Import remediated profiles into SQLite WAL store |
| `GET` | `/api/v1/mcp/configs` | Generate MCP client configuration snippets |
| `GET` | `/api/v1/audit-logs` | Read recent control-plane audit entries |
| `GET` | `/api/v1/events` | Server-Sent Events (`text/event-stream`) live status stream |

## 2. Native C-ABI Shared Library (`engine/ffi/prism_cabi.h` -> `libprism_engine.so`)

Callable from Flutter (`flutter_studio/lib/core/native/prism_engine_ffi.dart`) and Python (`prism_app/native_ffi.py`):

- `const char* prism_engine_version(void)` — Returns the compiled native engine version string.
- `int32_t prism_engine_module_count(void)` — Returns `35`.
- `int32_t prism_biometrics_generate_trajectory(uint64_t seed, double x0, double y0, double x1, double y1, double target_w, char* out_json_buf, size_t buf_len)` — Generates human-like cursor trajectory JSON.
- `int32_t prism_autofill_check_scope(const char* profile_a, const char* origin_a, const char* profile_b, const char* origin_b)` — Enforces strict per-profile origin scope (`1` = match, `0` = denied).
- `int32_t prism_webauthn_test_isolation(const char* profile_id, const char* rp_id, const char* attacker_profile_id)` — Verifies cross-profile FIDO2/WebAuthn credential denial (`1` = isolated).
- `int32_t prism_hardware_bus_is_blocked(const char* surface_id)` — Checks default-deny hardware bus guard (`webserial`, `webmidi`, `webnfc`, `webxr`).

## 3. Zero-Knowledge E2EE Sync Engine (`prism_app/sync_engine.py`)

Client-side cryptographic and conflict-resolution API (`prism-sync-v1`, zero external dependencies):

- `derive_envelope_keys(passphrase, salt, *, iterations=200_000) -> tuple[bytes, bytes]` — Derives independent 32-byte encryption and 32-byte MAC keys via PBKDF2-HMAC-SHA256.
- `encrypt_profile_envelope(profile_payload, passphrase, *, aad=None, iterations=200_000) -> dict` — Compresses payload with `zlib`, encrypts via SHA-256 CTR with fresh 16-byte salt/nonce, and authenticates header + ciphertext with Encrypt-then-MAC HMAC-SHA256.
- `decrypt_profile_envelope(envelope, passphrase) -> tuple[dict, dict]` — Verifies MAC in constant time (`hmac.compare_digest`) before decrypting; raises `SyncAuthenticationError` on wrong passphrase or tampering and `SyncFormatError` on malformed envelopes.
- `serialize_envelope(envelope) -> str` / `deserialize_envelope(raw_json) -> dict` — Canonical JSON envelope framing for transport to `sync_server_v1`.
- `advance_revision(revision, *, profile_id, device_id, payload, deleted=False, updated_at=None) -> dict` — Advances per-device vector clock and Lamport counter.
- `compare_vector_clocks(vc_local, vc_remote) -> str` — Returns `"equal"`, `"after"`, `"before"`, or `"concurrent"`.
- `merge_profile_revisions(local_rev, remote_rev) -> dict` — Commutative, idempotent multi-device merge preserving disjoint keys and resolving concurrent edits via deterministic total-order tie-breaking.
- `ZeroKnowledgeSyncEngine(device_id, *, iterations=200_000)` — High-level facade exposing `seal_revision`, `open_revision`, and `sync_merge`.

## 4. Standalone Zero-Knowledge Sync Server HTTP API (`sync_server_v1/server.py`, default `127.0.0.1:17888`)

All endpoints except `/sync/v1/health` require `Authorization: Bearer <PRISM_SYNC_TOKEN>` verified in constant time via `hmac.compare_digest`:

| Method | Endpoint | Purpose |
| --- | --- | --- |
| `GET` | `/sync/v1/health` | Service status, `zero_knowledge: true`, and SQLite `storage_journal_mode` (`wal`) |
| `POST` | `/sync/v1/lock/acquire` | Acquire a monotonic fencing-token lock (`profile_id`, optional `holder_id`, `ttl_seconds`) |
| `POST` | `/sync/v1/lock/release` | Release an active lock (`profile_id`, `fencing_token`, optional `holder_id`) |
| `PUT` | `/sync/v1/profiles/{profile_id}` | Upload an opaque encrypted blob (up to 64 MiB) guarded by `fencing_token`, optional `X-Prism-Holder-Id` and `X-Prism-Blob-SHA256` |
| `GET` | `/sync/v1/profiles/{profile_id}` | Download the opaque encrypted blob with `ETag` / `If-None-Match` (`304 Not Modified`), `X-Prism-Blob-SHA256`, `X-Prism-Version`, and `X-Prism-Fencing-Token` |

## 5. iOS Companion MethodChannel Bridge (`flutter_studio/ios/Runner/PrismNetworkBridge.swift`)

Registered on Flutter `MethodChannel` **`org.prismbrowser.studio/native`**:

| Method | Arguments | Behavior |
| --- | --- | --- |
| `configureProfileContainer` | `profileId` (String), `ephemeral` (Bool, default `true`) | Creates an isolated `WKWebsiteDataStore` (`nonPersistent()` or iOS 17+ `WKWebsiteDataStore(forIdentifier:)` deterministic UUID). |
| `clearProfileContainer` | `profileId` (String) | Purges all `WKWebsiteDataStore.allWebsiteDataTypes()` and clears proxy state for the profile. |
| `configureProxySettings` | `profileId`, `proxyHost`, `proxyPort` (`1..65535`), `scheme` (`socks5`/`http`/`https`) | Configures `NEProxySettings` (excluding loopback) and binds iOS 17+ `ProxyConfiguration` (`socksv5Proxy` / `httpCONNECTProxy`) to the profile's `WKWebsiteDataStore`. |
| `getPlatformCapabilities` | *(none)* | Reports `platform: "ios"`, `neProxySettingsSupported`, `wkWebsiteDataStoreNonPersistent`, and `wkPerProfileProxyConfigSupported` (iOS 17+). |
| `listIsolatedProfiles` | *(none)* | Lists active isolated `WKWebsiteDataStore` containers and configured proxy profile IDs. |

## 6. Standalone Security & Architecture Audit CLI (`scripts/security_audit_b06.py`)

```bash
python3 scripts/security_audit_b06.py [--repo-root /path/to/repo]
```

Emits a structured JSON compliance report to stdout and exits `0` when all 6 checks pass (`1` on any violation): `zero_js_injection`, `zero_copyleft_and_drm`, `architecture_hygiene`, `patch_series_integrity`, `compiled_ffi_library`, and `hardware_anchor_corpus`.
