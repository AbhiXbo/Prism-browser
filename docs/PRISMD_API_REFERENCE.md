<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# `prismd` Local Control Plane HTTP API Reference

**License:** MIT OR Apache-2.0  
**Source of Truth:** `daemon/src/http_server.cc` (`prismd-cpp20`, daemon version `0.1.0-alpha.83`, release `v0.1.0-alpha.84`)  
**Default Endpoint:** `http://127.0.0.1:17777` (configurable via `--port`)

---

## 1. Security Perimeter & Transport Model

`prismd` is a native C++20 HTTP/1.1 control-plane daemon designed strictly for local IPC. All responses are JSON (`Content-Type: application/json; charset=utf-8`), include `X-Prism-Daemon: prismd-cpp20`, and close the TCP connection after each response (`Connection: close`). Incoming request payloads are capped at `524288` bytes (512 KiB); connections without a complete `\r\n\r\n` header terminator are closed immediately.

### 1.1 Loopback Bind Enforcement (`127.0.0.1`)
- `HttpServer::Start()` refuses to start unless the configured bind host is `"127.0.0.1"` or `"localhost"`.
- The IPv4 listening socket (`AF_INET`, `SOCK_STREAM`) is always bound explicitly to `127.0.0.1` via `inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr)`, preventing accidental exposure on LAN or public network interfaces.

### 1.2 Anti-DNS-Rebinding `Host` Guard (`403 Forbidden`)
- On every request that supplies a `Host` header, `prismd` trims whitespace, lowercases the value, strips any trailing `:port` (for non-bracketed hosts), and verifies that the host is one of:
  - `127.0.0.1`
  - `localhost`
  - `[::1]`
- Requests with any other `Host` value are rejected before route dispatch with **`403 Forbidden`**:
  ```json
  {"error":"DNS-rebinding Host header blocked"}
  ```

### 1.3 Anti-CSRF `Sec-Fetch-Site` Guard (`403 Forbidden`)
- If the request includes `Sec-Fetch-Site: cross-site` (case-insensitive), `prismd` rejects it before route dispatch with **`403 Forbidden`**:
  ```json
  {"error":"Cross-site CSRF request blocked"}
  ```

### 1.4 Loopback Rate Limiter (`429 Too Many Requests`)
- `prismd` enforces a per-route (`<method>:<path>`) runaway-loop rate limit of `500` requests per second via `rate_limiter_.Allow(...)`.
- Requests exceeding the limit are rejected before route dispatch with **`429 Too Many Requests`**:
  ```json
  {"error":"Loopback rate limit exceeded"}
  ```

### 1.5 Unmatched Routes (`404 Not Found`)
- Any request whose method and path do not match one of the 83 live `/api/v1/*` routes below returns **`404 Not Found`**:
  ```json
  {"error":"Endpoint not found"}
  ```

---

## 2. Endpoint Summary (83 Live Routes)

| Subsystem | Method | Path | Success Status |
| :--- | :--- | :--- | :--- |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/health` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/diagnostics` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/processes` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/stats` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/fleet/summary` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/fleet/quota` | `200 OK` |
| Health, Diagnostics, Fleet & Process Stats | `GET` | `/api/v1/readiness` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles` | `201 Created` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `DELETE` | `/api/v1/profiles/{profile_id}` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/meta` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/meta` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/bundle` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/clone` | `201 Created` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/launch` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/stop` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/snapshots` | `201 Created` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/snapshots` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/snapshots/{snapshot_id}` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/snapshots/retention-plan` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/{profile_id}/validate` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `POST` | `/api/v1/profiles/{profile_id}/policy-check` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/collision-audit` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/diff` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/by-tag` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/by-group` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/batch-status` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/check-name` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/tags/catalog` | `200 OK` |
| Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision & Diff | `GET` | `/api/v1/profiles/drift` | `200 OK` |
| Engines (Register, Status, Verification & Summary) | `POST` | `/api/v1/engines/register` | `201 Created` |
| Engines (Register, Status, Verification & Summary) | `GET` | `/api/v1/engines/status` | `200 OK` |
| Engines (Register, Status, Verification & Summary) | `GET` | `/api/v1/engines/verify-all` | `200 OK` |
| Engines (Register, Status, Verification & Summary) | `GET` | `/api/v1/engines/summary` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `POST` | `/api/v1/proxies/start` | `201 Created` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `POST` | `/api/v1/proxies/stop` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `GET` | `/api/v1/proxies` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `GET` | `/api/v1/proxies/summary` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `POST` | `/api/v1/proxies/probe` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `POST` | `/api/v1/proxies/bulk-parse` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `POST` | `/api/v1/proxies/validate` | `200 OK` |
| Proxies (HTTP + SOCKS5, Summary, Probe, Bulk Parse & Validate) | `GET` | `/api/v1/proxies/rotation-plan` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/anchors` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/anchors/{anchor_id}` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/anchors/compat` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/anchors/recommend` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/anchors/stats` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `POST` | `/api/v1/captures/import` | `201 Created` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/captures` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/captures/{capture_id}` | `200 OK` |
| Hardware Anchors & Real-Device Captures | `GET` | `/api/v1/captures/summary` | `200 OK` |
| OpenSSL AES-256-GCM Vault, TOTP & Cookies | `POST` | `/api/v1/vault/encrypt` | `200 OK` |
| OpenSSL AES-256-GCM Vault, TOTP & Cookies | `POST` | `/api/v1/vault/decrypt` | `200 OK` |
| OpenSSL AES-256-GCM Vault, TOTP & Cookies | `POST` | `/api/v1/vault/totp` | `200 OK` |
| OpenSSL AES-256-GCM Vault, TOTP & Cookies | `POST` | `/api/v1/vault/parse-cookies` | `200 OK` |
| Encrypted Sync Bundles & Export Manifest | `POST` | `/api/v1/profiles/export-encrypted` | `200 OK` |
| Encrypted Sync Bundles & Export Manifest | `POST` | `/api/v1/profiles/import-encrypted` | `200 OK` |
| Encrypted Sync Bundles & Export Manifest | `GET` | `/api/v1/export/manifest` | `200 OK` |
| Encrypted Sync Bundles & Export Manifest | `POST` | `/api/v1/bundles/verify` | `200 OK` |
| SHA-256 Audit Ledger | `GET` | `/api/v1/audit-logs` | `200 OK` |
| SHA-256 Audit Ledger | `GET` | `/api/v1/audit-logs/verify` | `200 OK` |
| SHA-256 Audit Ledger | `GET` | `/api/v1/audit-logs/summary` | `200 OK` |
| SHA-256 Audit Ledger | `GET` | `/api/v1/audit-logs/search` | `200 OK` |
| SHA-256 Audit Ledger | `GET` | `/api/v1/audit-logs/export` | `200 OK` |
| Storage Budget & Profile Preflight | `GET` | `/api/v1/storage/budget` | `200 OK` |
| Storage Budget & Profile Preflight | `GET` | `/api/v1/profiles/{profile_id}/preflight` | `200 OK` |
| Fleet Hygiene & Snapshot Diff | `GET` | `/api/v1/fleet/hygiene` | `200 OK` |
| Fleet Hygiene & Snapshot Diff | `GET` | `/api/v1/profiles/{profile_id}/snapshots/diff` | `200 OK` |
| Anchor Coverage Matrix & Audit Chain Verification | `GET` | `/api/v1/anchors/matrix` | `200 OK` |
| Profile Clone Plan & Proxy Relay Health | `GET` | `/api/v1/profiles/{profile_id}/clone-plan` | `200 OK` |
| Profile Clone Plan & Proxy Relay Health | `GET` | `/api/v1/proxies/health` | `200 OK` |
| Profile Export Plan & Fleet Timeline | `GET` | `/api/v1/profiles/{profile_id}/export-plan` | `200 OK` |
| Profile Export Plan & Fleet Timeline | `GET` | `/api/v1/fleet/timeline` | `200 OK` |
| Profile Health Score & Capture Matrix | `GET` | `/api/v1/profiles/{profile_id}/health-score` | `200 OK` |
| Profile Health Score & Capture Matrix | `GET` | `/api/v1/captures/matrix` | `200 OK` |
| Tag Matrix & Fleet Compliance | `GET` | `/api/v1/tags/matrix` | `200 OK` |
| Tag Matrix & Fleet Compliance | `GET` | `/api/v1/fleet/compliance` | `200 OK` |
| Canvas Shadow Blur Guard & QUIC Idle FPI Locks Audit | `GET` | `/api/v1/privacy/canvas-shadow-blur-guard` | `200 OK` |
| Canvas Shadow Blur Guard & QUIC Idle FPI Locks Audit | `GET` | `/api/v1/privacy/quic-idle-fpi-locks-audit` | `200 OK` |
| Element Render Timing Guard & HTTP/3 Priority FPI Audit | `GET` | `/api/v1/privacy/element-render-timing-guard` | `200 OK` |
| Element Render Timing Guard & HTTP/3 Priority FPI Audit | `GET` | `/api/v1/privacy/http3-priority-fpi-audit` | `200 OK` |
| WebGL2 Uniform Block Guard & Wasm Multi-Memory FPI Audit | `GET` | `/api/v1/privacy/webgl2-uniform-block-guard` | `200 OK` |
| WebGL2 Uniform Block Guard & Wasm Multi-Memory FPI Audit | `GET` | `/api/v1/privacy/wasm-multi-memory-fpi-audit` | `200 OK` |

---

## 3. Health, Diagnostics, Fleet & Process Stats

### `GET /api/v1/health`
Returns daemon liveness, native C++20 engine metadata, and live runtime counters.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `status` (string): `"ok"`
    - `daemon` (string): `"prismd-cpp20"`
    - `version` (string): `"0.1.0-alpha.83"`
    - `engine_version` (string): version string from `prism_engine_version()`
    - `cpp20_modules` (integer): module count from `prism_engine_module_count()`
    - `native_cpp_only` (boolean): `true`
    - `js_injection` (boolean): `false`
    - `python_runtime_required` (boolean): `false`
    - `active_relays` (integer): count of active local proxy relays
    - `running_profiles` (integer): count of running profile browser processes
    - `stored_captures` (integer): count of imported real-device captures

### `GET /api/v1/diagnostics`
Runs native daemon health and integrity diagnostics (`RunDaemonDiagnostics`) across the compiled C++20 engine module count, live SHA-256 verification of all registered engine binaries, the SHA-256 audit ledger chain, and the host platform.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `overall_ok` (boolean): `true` when `tampered_engines == 0`, `audit_chain_valid == true`, and `engine_modules == 35`
    - `engine_modules` (integer): compiled C++20 engine module count from `prism_engine_module_count()`
    - `verified_engines` (integer): count of registered native engine binaries passing SHA-256 verification
    - `tampered_engines` (integer): count of registered native engine binaries failing SHA-256 verification
    - `audit_chain_valid` (boolean): live result of `AuditLedger::VerifyChain()`
    - `platform` (string): host platform identifier from `prismd::platform::PlatformName()`

### `GET /api/v1/processes`
Lists all currently running browser profile processes managed by `prismd`.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of running processes
    - `processes` (array of objects):
      - `profile_id` (string)
      - `pid` (integer): OS process ID
      - `proxy_port` (integer): attached local relay port (`0` if none)

### `GET /api/v1/stats`
Returns aggregated daemon runtime statistics across profiles, registered engines, proxy relays, running processes, captures, and the SHA-256 audit ledger (`ComputeDaemonStats`).

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profiles_total` (integer): total count of stored browser profiles
    - `chromium_profiles` (integer): count of profiles configured with `engine_flavor == "chromium"`
    - `gecko_profiles` (integer): count of profiles configured with `engine_flavor == "gecko"`
    - `registered_engines` (integer): count of registered native engine binaries
    - `active_relays` (integer): count of active local proxy relays
    - `running_processes` (integer): count of running profile browser processes
    - `stored_captures` (integer): count of imported real-device captures
    - `audit_chain_valid` (boolean): live result of `AuditLedger::VerifyChain()`

### `GET /api/v1/fleet/summary`
Returns a fleet-wide operational summary aggregating profile counts, running browser processes, active local proxy relays, total snapshots, and distributions by engine flavor and hardware anchor.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total count of stored browser profiles
    - `running_profiles` (integer): count of currently running profile browser processes
    - `active_relays` (integer): count of active local proxy relays
    - `total_snapshots` (integer): total count of snapshots across all stored profiles
    - `by_engine_flavor` (object): map of engine flavor identifiers (e.g., `chromium`, `gecko`) to integer profile counts
    - `by_anchor_id` (object): map of hardware anchor identifiers to integer profile counts

### `GET /api/v1/fleet/quota`
Evaluates current fleet profile and snapshot counts against configured capacity limits, reporting whether usage is within quota along with percentage utilization for both profiles and snapshots.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `within_quota` (boolean): `true` when both `profile_count <= max_profiles` and `snapshot_count <= max_snapshots`
    - `profile_count` (integer): current total count of stored browser profiles
    - `max_profiles` (integer): maximum allowed browser profiles under the fleet quota
    - `snapshot_count` (integer): current total count of snapshots across all stored profiles
    - `max_snapshots` (integer): maximum allowed snapshots under the fleet quota
    - `profile_utilization_pct` (number): percentage of `max_profiles` currently utilized
    - `snapshot_utilization_pct` (number): percentage of `max_snapshots` currently utilized

### `GET /api/v1/readiness`
Evaluates overall daemon operational readiness across the SHA-256 audit ledger, registered native engines, stored profiles, imported real-device captures, and built-in hardware anchors, reporting any readiness issues.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `ready` (boolean): `true` when all readiness checks pass and `issues` is empty
    - `audit_chain_valid` (boolean): live result of `AuditLedger::VerifyChain()`
    - `engine_count` (integer): total count of registered native engine binaries
    - `valid_engine_count` (integer): count of registered native engine binaries passing live SHA-256 integrity verification
    - `profile_count` (integer): total count of stored browser profiles
    - `capture_count` (integer): total count of imported real-device captures
    - `anchor_count` (integer): total count of built-in OS-coherent hardware anchors
    - `issues` (array of strings): list of readiness issues detected (empty array `[]` when `ready` is `true`)

---

## 4. Profiles, Metadata, Clone, Bundle, Snapshots, Validation, Policy, Collision Audit & Diff

### `GET /api/v1/profiles`
Lists stored browser profiles, with optional query-string filtering by search term and engine flavor (`FilterProfiles`).

- **Query Parameters:**
  - `search` (string, optional): case-insensitive substring filter matched against `name`, `anchor_id`, or `id`
  - `engine` (string, optional): case-insensitive exact match filter against `engine_flavor` (e.g., `chromium`, `gecko`)
  - Example: `GET /api/v1/profiles?search=work&engine=chromium`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching profiles
    - `profiles` (array of objects):
      - `id` (string)
      - `name` (string)
      - `anchor_id` (string)
      - `engine_flavor` (string)
      - `created_at` (string)

### `POST /api/v1/profiles`
Creates a new browser profile and appends a `profile.create` entry (`<id>:<name>`) to the SHA-256 audit ledger.

- **Request JSON:**
  - `name` (string): display name
  - `anchor_id` (string): hardware anchor identifier
  - `engine_flavor` (string): target native engine flavor (e.g., `chromium`, `gecko`)
- **Responses:**
  - **`201 Created`**
    - `id` (string)
    - `name` (string)
    - `anchor_id` (string)
    - `engine_flavor` (string)
    - `created_at` (string)

### `DELETE /api/v1/profiles/{profile_id}`
Stops any running process and local proxy relay for `{profile_id}`, then deletes the profile record.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**: `{"deleted": true, "id": "<profile_id>"}`
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `POST /api/v1/profiles/{profile_id}/meta`
Creates or updates crash-safe persisted metadata (group name, comma-separated tags, and notes) for `{profile_id}` in `ProfileMetaStore`.

- **Path Parameter:** `profile_id` (string)
- **Request JSON:**
  - `group_name` (string, optional): logical group name for the profile
  - `tags_csv` (string, optional): comma-separated tag list
  - `notes` (string, optional): free-form profile notes
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string)
    - `group_name` (string)
    - `tags_csv` (string)
    - `notes` (string)
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/profiles/{profile_id}/meta`
Retrieves persisted group, tags, and notes metadata for `{profile_id}` from `ProfileMetaStore`.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string)
    - `group_name` (string)
    - `tags_csv` (string)
    - `notes` (string)
  - **`404 Not Found`**: `{"error": "Profile metadata not found"}`

### `GET /api/v1/profiles/{profile_id}/bundle`
Builds a deterministic JSON bundle combining the profile record and any persisted `ProfileMetaStore` metadata (`BuildProfileBundle`) together with its SHA-256 hex digest.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string)
    - `sha256` (string): SHA-256 hex digest computed over the deterministic `bundle` JSON payload
    - `bundle` (object):
      - `id` (string)
      - `name` (string)
      - `anchor_id` (string)
      - `engine_flavor` (string)
      - `created_at` (string)
      - `group_name` (string): persisted group name (empty string `""` if unset)
      - `tags_csv` (string): comma-separated tag list (empty string `""` if unset)
      - `notes` (string): free-form profile notes (empty string `""` if unset)
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `POST /api/v1/profiles/{profile_id}/clone`
Clones an existing profile record and appends a `profile.clone` entry (`<source_id>-><cloned_id>`) to the SHA-256 audit ledger.

- **Path Parameter:** `profile_id` (string)
- **Request JSON:**
  - `name` (string, optional): name for the cloned profile
- **Responses:**
  - **`201 Created`**
    - `id` (string)
    - `name` (string)
    - `anchor_id` (string)
    - `engine_flavor` (string)
    - `created_at` (string)
  - **`404 Not Found`**: `{"error": "Source profile not found"}`

### `POST /api/v1/profiles/{profile_id}/launch`
Launches a native browser process for `{profile_id}`. If an active proxy relay exists for `{profile_id}`, its loopback `local_port` is attached automatically.

- **Path Parameter:** `profile_id` (string)
- **Request JSON:**
  - `binary_path` (string): path to the verified native engine binary
  - `capture_id` (string, optional): imported real-device capture ID to bind
- **Responses:**
  - **`200 OK`**
    - `launched` (boolean): `true`
    - `profile_id` (string)
    - `pid` (integer)
    - `profile_config_path` (string): generated native profile JSON path
    - `user_data_dir` (string): isolated profile data directory
    - `proxy_port` (integer): bound loopback relay port (`0` if none)
  - **`404 Not Found`**: `{"error": "Profile not found"}`
  - **`409 Conflict`**: `{"error": "<launch failure reason>"}`

### `POST /api/v1/profiles/{profile_id}/stop`
Stops the running browser process associated with `{profile_id}`.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**: `{"stopped": true, "profile_id": "<profile_id>"}`
  - **`404 Not Found`**: `{"error": "Profile process not running"}`

### `POST /api/v1/profiles/{profile_id}/snapshots`
Creates a SHA-256-verified snapshot of `{profile_id}` and appends a `profile.snapshot` entry (`<profile_id>:<snapshot_id>`) to the SHA-256 audit ledger.

- **Path Parameter:** `profile_id` (string)
- **Request JSON:**
  - `label` (string): human-readable snapshot label
- **Responses:**
  - **`201 Created`**
    - `snapshot_id` (string)
    - `profile_id` (string)
    - `label` (string)
    - `sha256` (string): SHA-256 digest of the snapshot archive
    - `verified` (boolean): result of immediate post-creation SHA-256 verification
  - **`404 Not Found`**: `{"error": "Profile not found"}`
  - **`500 Internal Server Error`**: `{"error": "Failed to create snapshot"}`

### `GET /api/v1/profiles/{profile_id}/snapshots`
Lists all snapshots for `{profile_id}` with live SHA-256 integrity verification.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer)
    - `snapshots` (array of objects):
      - `snapshot_id` (string)
      - `label` (string)
      - `sha256` (string)
      - `verified` (boolean)

### `GET /api/v1/profiles/{profile_id}/snapshots/{snapshot_id}`
Retrieves a single snapshot record for `{profile_id}` by exact `{snapshot_id}` (`FindSnapshotById`) with live SHA-256 integrity verification.

- **Path Parameters:**
  - `profile_id` (string)
  - `snapshot_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `snapshot_id` (string)
    - `profile_id` (string)
    - `label` (string)
    - `sha256` (string): SHA-256 digest of the snapshot archive
    - `verified` (boolean): live result of `SnapshotStore::VerifySnapshot(profile_id, snapshot_id)`
  - **`404 Not Found`**: `{"error": "Snapshot not found"}`

### `GET /api/v1/profiles/{profile_id}/snapshots/retention-plan`
Computes a dry-run snapshot retention plan for `{profile_id}`, reporting total snapshots, how many newest snapshots will be retained, how many will be pruned, and the list of snapshot IDs selected for pruning.

- **Path Parameter:** `profile_id` (string)
- **Query Parameters:**
  - `keep` (integer, optional): maximum number of newest snapshots to retain (`<n>`)
  - Example: `GET /api/v1/profiles/{profile_id}/snapshots/retention-plan?keep=<n>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique profile identifier
    - `total_snapshots` (integer): total number of snapshots currently stored for `{profile_id}`
    - `keep_count` (integer): number of snapshots retained under the retention plan
    - `prune_count` (integer): number of snapshots scheduled for pruning
    - `prune_snapshot_ids` (array of strings): list of snapshot IDs selected for pruning
  - **`404 Not Found`**: `{"error": "Profile not found"}` (returned when `{profile_id}` does not exist)

### `GET /api/v1/profiles/{profile_id}/validate`
Validates the stored configuration and coherence of `{profile_id}`, returning any blocking validation errors and non-blocking warnings.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `valid` (boolean): `true` when `errors` is empty
    - `profile_id` (string)
    - `errors` (array of strings): blocking validation errors detected for the profile
    - `warnings` (array of strings): non-blocking configuration warnings detected for the profile
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `POST /api/v1/profiles/{profile_id}/policy-check`
Evaluates pre-launch policy rules for `{profile_id}`, checking engine registration/integrity and proxy relay readiness.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `launch_allowed` (boolean)
    - `verified_engine_present` (boolean)
    - `proxy_relay_active` (boolean)
    - `blockers` (array of strings)
    - `warnings` (array of strings)
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/profiles/collision-audit`
Audits all stored profiles for duplicate names or duplicate hardware anchors and computes an overall uniqueness score.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer)
    - `duplicate_names` (integer)
    - `duplicate_anchors` (integer)
    - `uniqueness_score` (number)
    - `findings` (array of strings)

### `GET /api/v1/profiles/diff`
Compares two stored browser profiles (`CompareProfiles`) across `name`, `anchor_id`, and `engine_flavor`, reporting whether they are identical and listing any differing fields.

- **Query Parameters:**
  - `a` (string, required): first profile ID (`<id1>`)
  - `b` (string, required): second profile ID (`<id2>`)
  - Example: `GET /api/v1/profiles/diff?a=<id1>&b=<id2>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_a_id` (string): ID of the first compared profile
    - `profile_b_id` (string): ID of the second compared profile
    - `identical` (boolean): `true` when `changed_fields` is empty
    - `changed_fields` (array of strings): differing field names among `name`, `anchor_id`, and `engine_flavor`
  - **`400 Bad Request`**: `{"error": "<missing query parameter error>"}` (returned when `a` or `b` query parameter is missing)
  - **`404 Not Found`**: `{"error": "<profile not found error>"}` (returned when either profile `a` or profile `b` does not exist)

### `GET /api/v1/profiles/by-tag`
Lists stored browser profiles whose persisted `ProfileMetaStore` metadata (`tags_csv`) includes the requested tag.

- **Query Parameters:**
  - `tag` (string, required): tag value to match against each profile's persisted `tags_csv` metadata
  - Example: `GET /api/v1/profiles/by-tag?tag=<tag>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching profiles
    - `profiles` (array of objects):
      - `id` (string)
      - `name` (string)
      - `anchor_id` (string)
      - `engine_flavor` (string)
      - `created_at` (string)

### `GET /api/v1/profiles/by-group`
Lists stored browser profiles whose persisted `ProfileMetaStore` metadata (`group_name`) matches the requested group.

- **Query Parameters:**
  - `group` (string, required): group name to match against each profile's persisted `group_name` metadata
  - Example: `GET /api/v1/profiles/by-group?group=<group>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching profiles
    - `profiles` (array of objects):
      - `id` (string)
      - `name` (string)
      - `anchor_id` (string)
      - `engine_flavor` (string)
      - `created_at` (string)

### `GET /api/v1/profiles/batch-status`
Returns a consolidated runtime status snapshot across all stored browser profiles, combining profile identity, live process state, local proxy relay status, and persisted group metadata.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): total number of profiles returned
    - `profiles` (array of objects):
      - `profile_id` (string): unique profile identifier
      - `name` (string): profile display name
      - `anchor_id` (string): hardware anchor identifier
      - `engine_flavor` (string): configured native engine flavor (e.g., `chromium`, `gecko`)
      - `running` (boolean): `true` if a browser process is currently running for this profile
      - `relay_active` (boolean): `true` if a local loopback proxy relay is currently active for this profile
      - `group_name` (string): persisted group name from `ProfileMetaStore` (empty string `""` if unset)

### `GET /api/v1/profiles/check-name`
Validates and normalizes a candidate profile name, derives its canonical slug, and checks whether the name is available across all stored browser profiles.

- **Query Parameters:**
  - `name` (string, required): candidate profile display name to validate and check for availability (`<name>`)
  - Example: `GET /api/v1/profiles/check-name?name=<name>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `valid` (boolean): `true` when the candidate profile name passes validation rules
    - `available` (boolean): `true` when no existing profile uses the normalized name or slug
    - `normalized_name` (string): trimmed and normalized form of the candidate profile name
    - `slug` (string): canonical slug derived from `normalized_name`
    - `reason` (string): human-readable validation or availability reason (empty string `""` when valid and available)

### `GET /api/v1/tags/catalog`
Aggregates persisted `ProfileMetaStore` tag and group metadata across all stored browser profiles, returning the count of profiles with metadata along with per-tag and per-group occurrence counts.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles_with_meta` (integer): total number of profiles with persisted `ProfileMetaStore` metadata
    - `tag_counts` (object): map of tag names to integer profile counts
    - `group_counts` (object): map of persisted group names to integer profile counts

### `GET /api/v1/profiles/drift`
Analyzes all stored browser profiles against the hardware anchor catalog for unknown anchors, OS mismatches, and duplicate hardware seeds.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of stored profiles analyzed
    - `clean_profiles` (integer): count of profiles with no drift findings
    - `drifted_profiles` (integer): count of profiles with one or more drift findings
    - `unknown_anchor_count` (integer): count of profiles referencing an unknown hardware anchor ID
    - `os_mismatch_count` (integer): count of profiles whose OS configuration does not match their hardware anchor
    - `duplicate_seed_count` (integer): count of duplicate hardware seed occurrences detected across profiles
    - `findings` (array): per-profile drift findings covering unknown anchors, OS mismatches, and duplicate hardware seeds

---

## 5. Engines (Register, Status, Verification & Summary)

### `POST /api/v1/engines/register`
Registers a native Prism-patched browser engine binary, computes its SHA-256 digest, records the C++20 module count, and appends an `engine.register` entry (`<engine>:<version>`) to the SHA-256 audit ledger.

- **Request JSON:**
  - `engine` (string, required): engine identifier
  - `version` (string, required): engine version string
  - `binary_path` (string, required): filesystem path to the readable engine binary
- **Responses:**
  - **`201 Created`**
    - `registered` (boolean): `true`
    - `engine` (string)
    - `version` (string)
    - `integrity_valid` (boolean)
  - **`400 Bad Request`**: `{"error": "Missing engine, version, or binary_path"}`
  - **`422 Unprocessable Entity`**: `{"error": "Engine binary not readable for SHA-256 registration"}`

### `GET /api/v1/engines/status`
Lists all registered native engine binaries and verifies each binary's live SHA-256 integrity.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `stock_chrome_faking` (boolean): `false`
    - `installed_count` (integer)
    - `engines` (array of objects):
      - `engine` (string)
      - `version` (string)
      - `sha256` (string)
      - `cpp_modules` (integer)
      - `integrity_valid` (boolean)

### `GET /api/v1/engines/verify-all`
Re-verifies live SHA-256 integrity across all registered native engine binaries (`VerifyAllRegisteredEngines`) and returns an aggregate verification manifest summary.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total` (integer): total count of registered engine binaries verified
    - `valid` (integer): count of engines passing SHA-256 integrity verification
    - `tampered` (integer): count of engines failing SHA-256 integrity verification
    - `tampered_ids` (array of strings): list of `<engine>:<version>` identifiers for binaries that failed verification

### `GET /api/v1/engines/summary`
Aggregates registered native engine counts, live SHA-256 integrity verification totals, and per-engine distribution (`SummarizeEngines`).

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_registered` (integer): total count of registered native engine binaries
    - `valid_count` (integer): count of registered engine binaries passing live SHA-256 integrity verification
    - `invalid_count` (integer): count of registered engine binaries failing live SHA-256 integrity verification
    - `by_engine` (object): map of engine identifiers to integer counts of registered binaries

---

## 6. Proxies (HTTP + SOCKS5 Local Auth Relays, Summary, Probe, Bulk Parse & Validate)

`prismd` runs per-profile ephemeral loopback relays on `127.0.0.1` that forward `CONNECT` tunnels to upstream `http` or `socks5` proxies and inject upstream credentials locally without exposing secrets on browser command lines.

### `POST /api/v1/proxies/start`
Starts a local loopback proxy relay for a profile.

- **Request JSON:**
  - `profile_id` (string, required)
  - `upstream_scheme` (string, required): `"http"` or `"socks5"` (case-insensitive)
  - `upstream_host` (string, required)
  - `upstream_port` (integer, required): `1..65535`
  - `username` (string, optional)
  - `password` (string, optional)
- **Responses:**
  - **`201 Created`**
    - `profile_id` (string)
    - `local_host` (string): `"127.0.0.1"`
    - `local_port` (integer): assigned ephemeral loopback port
    - `upstream_scheme` (string): `"http"` or `"socks5"`
    - `authenticated` (boolean): `true` when upstream credentials are configured
  - **`400 Bad Request`**: `{"error": "Invalid proxy relay configuration"}`

### `POST /api/v1/proxies/stop`
Stops the active local proxy relay for a profile.

- **Request JSON:**
  - `profile_id` (string)
- **Responses:**
  - **`200 OK`**: `{"stopped": true, "profile_id": "<profile_id>"}`
  - **`404 Not Found`**: `{"error": "Proxy relay not found"}`

### `GET /api/v1/proxies`
Lists all active local proxy relays.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer)
    - `relays` (array of objects):
      - `profile_id` (string)
      - `local_host` (string)
      - `local_port` (integer)
      - `upstream_scheme` (string)
      - `authenticated` (boolean)

### `GET /api/v1/proxies/summary`
Aggregates active local proxy relay counts by upstream scheme (`http` vs `socks5`) and lists all associated profile IDs (`SummarizeRelays`).

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active` (integer): total count of active local proxy relays
    - `http_count` (integer): count of active relays forwarding to upstream `http` proxies
    - `socks5_count` (integer): count of active relays forwarding to upstream `socks5` proxies
    - `profile_ids` (array of strings): list of `profile_id` values with an active relay

### `POST /api/v1/proxies/probe`
Performs a non-blocking POSIX TCP reachability and connect-latency probe against a target proxy endpoint with a `2000` ms timeout (`ProbeTcpEndpoint`).

- **Request JSON:**
  - `host` (string, required): upstream proxy hostname or IP address
  - `port` (integer, required): upstream proxy TCP port (`1..65535`)
- **Responses:**
  - **`200 OK`**
    - `reachable` (boolean): `true` if the TCP handshake succeeded within the timeout
    - `latency_ms` (number): measured TCP connect latency in milliseconds
    - `error` (string): error description (empty string `""` when `reachable` is `true`)

### `POST /api/v1/proxies/bulk-parse`
Parses a newline-delimited list of proxy definitions (`ParseBulkProxyList`). Supports `http://[user:pass@]host:port`, `socks5://[user:pass@]host:port`, `host:port`, and `host:port:user:pass` (including bracketed IPv6 hosts); blank lines and `#`-prefixed comments are ignored, and schemeless entries default to `"http"`.

- **Request JSON:**
  - `raw` (string, required): newline-delimited proxy list text
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of valid parsed proxy entries
    - `skipped_lines` (integer): number of malformed non-empty, non-comment lines skipped
    - `entries` (array of objects):
      - `scheme` (string): `"http"` or `"socks5"`
      - `host` (string)
      - `port` (integer): `1..65535`
      - `authenticated` (boolean): `true` when upstream credentials are present

### `POST /api/v1/proxies/validate`
Validates and parses a single proxy URL string (e.g., `http://[user:pass@]host:port` or `socks5://[user:pass@]host:port`), returning its parsed components, authentication presence flag, and any validation error.

- **Request JSON:**
  - `url` (string, required): proxy URL string to validate and parse
- **Responses:**
  - **`200 OK`**
    - `valid` (boolean): `true` when `url` is a syntactically valid proxy URL
    - `scheme` (string): parsed proxy scheme (e.g., `"http"`, `"socks5"`; empty string `""` when invalid)
    - `host` (string): parsed upstream proxy hostname or IP address (empty string `""` when invalid)
    - `port` (integer): parsed upstream proxy TCP port (`1..65535`; `0` when invalid)
    - `has_auth` (boolean): `true` when upstream authentication credentials are present in `url`
    - `error` (string): validation error message (empty string `""` when `valid` is `true`)

### `GET /api/v1/proxies/rotation-plan`
Analyzes proxy endpoint concentration across stored browser profiles (with credentials stripped) and recommends proxy rotation when profile density on any endpoint meets or exceeds the configured threshold.

- **Query Parameters:**
  - `threshold` (integer, optional): profile-per-endpoint concentration threshold for recommending rotation (default `2`)
  - Example: `GET /api/v1/proxies/rotation-plan?threshold=2`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of stored profiles analyzed
    - `proxied_profiles` (integer): count of profiles configured with a proxy endpoint
    - `direct_profiles` (integer): count of profiles without a configured proxy endpoint
    - `unique_endpoints` (integer): count of distinct proxy endpoints across proxied profiles (with credentials stripped)
    - `max_profiles_per_endpoint` (integer): highest number of profiles sharing a single proxy endpoint
    - `threshold` (integer): concentration threshold applied to evaluate rotation recommendations (default `2`)
    - `rotation_recommended` (boolean): `true` when `max_profiles_per_endpoint` meets or exceeds `threshold`
    - `clusters` (array): proxy endpoint concentration clusters across profiles (with credentials stripped)

---

## 7. Hardware Anchors & Real-Device Captures

### `GET /api/v1/anchors`
Lists OS-coherent real-hardware anchor definitions available in `prismd` for profile creation across Windows, macOS, Linux, and Android, with optional OS-family filtering (`FilterAnchorsByOs`).

- **Query Parameters:**
  - `os` (string, optional): case-insensitive exact match filter against `os_family` (`windows`, `macos`, `linux`, or `android`); returns all built-in anchors when omitted or empty
  - Example: `GET /api/v1/anchors?os=macos`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching hardware anchor entries
    - `anchors` (array of objects):
      - `anchor_id` (string): unique hardware anchor identifier (e.g., `windows-11-rtx4070`, `macos-15-m3pro`)
      - `os_family` (string): operating system family (`windows`, `macos`, `linux`, or `android`)
      - `gpu_renderer` (string): OS-coherent GPU/WebGL renderer string
      - `timezone` (string): IANA timezone string associated with the hardware anchor

### `GET /api/v1/anchors/{anchor_id}`
Looks up a single built-in OS-coherent hardware anchor definition by exact `anchor_id` (`FindAnchorById`).

- **Path Parameter:** `anchor_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `anchor_id` (string): unique hardware anchor identifier
    - `os_family` (string): operating system family (`windows`, `macos`, `linux`, or `android`)
    - `gpu_renderer` (string): OS-coherent GPU/WebGL renderer string
    - `timezone` (string): IANA timezone string associated with the hardware anchor
  - **`404 Not Found`**: `{"error": "Anchor not found"}`

### `GET /api/v1/anchors/compat`
Evaluates compatibility between a built-in OS-coherent hardware anchor and a target native engine flavor, reporting whether the anchor was found, whether the pairing is compatible, the anchor's operating system family, and compatibility notes.

- **Query Parameters:**
  - `anchor_id` (string, required): hardware anchor identifier to evaluate (e.g., `windows-11-rtx4070`, `macos-15-m3pro`)
  - `engine` (string, required): target native engine flavor (e.g., `chromium`, `gecko`)
  - Example: `GET /api/v1/anchors/compat?anchor_id=<id>&engine=<flavor>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `compatible` (boolean): `true` when the hardware anchor exists and is compatible with the requested engine flavor
    - `anchor_found` (boolean): `true` when `anchor_id` matches a built-in hardware anchor definition
    - `anchor_id` (string): requested hardware anchor identifier
    - `engine_flavor` (string): target native engine flavor evaluated
    - `os_family` (string): operating system family of the matched anchor (`windows`, `macos`, `linux`, or `android`; empty string `""` when `anchor_found` is `false`)
    - `notes` (string): human-readable compatibility explanation or diagnostic notes

### `GET /api/v1/anchors/recommend`
Recommends built-in OS-coherent real-hardware anchor definitions filtered by optional OS family and GPU/WebGL renderer keyword (`RecommendAnchors`), sorted deterministically by `anchor_id` and capped by `limit`.

- **Query Parameters:**
  - `os` (string, optional): case-insensitive exact match filter against `os_family` (`windows`, `macos`, `linux`, or `android`); matches all OS families when omitted or empty
  - `gpu` (string, optional): case-insensitive substring filter matched against `gpu_renderer` (`<keyword>`); matches all GPU renderers when omitted or empty
  - `limit` (integer, optional): maximum number of recommended anchors to return (`<n>`, default `5`)
  - Example: `GET /api/v1/anchors/recommend?os=<os>&gpu=<keyword>&limit=<n>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of recommended hardware anchor entries returned
    - `anchors` (array of objects):
      - `anchor_id` (string): unique hardware anchor identifier (e.g., `windows-11-rtx4070`, `macos-15-m3pro`)
      - `os_family` (string): operating system family (`windows`, `macos`, `linux`, or `android`)
      - `gpu_renderer` (string): OS-coherent GPU/WebGL renderer string
      - `timezone` (string): IANA timezone string associated with the hardware anchor

### `GET /api/v1/anchors/stats`
Aggregates built-in OS-coherent hardware anchor statistics, returning the total anchor count, per-OS-family distribution, and distinct timezone summary across all built-in hardware anchors.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total count of built-in OS-coherent hardware anchors
    - `by_os_family` (object): map of operating system family identifiers (e.g., `windows`, `macos`, `linux`, `android`) to integer anchor counts
    - `unique_timezones`: distinct IANA timezone values observed across built-in hardware anchors

### `POST /api/v1/captures/import`
Validates and imports a real-device hardware/telemetry capture record, storing the raw JSON payload and its SHA-256 digest.

- **Request JSON:**
  - `capture_id` (string)
  - `os_family` (string)
  - `gpu_renderer` (string)
  - `user_agent` (string)
  - `timezone` (string)
  - `locale` (string)
- **Responses:**
  - **`201 Created`**
    - `imported` (boolean): `true`
    - `capture_id` (string)
    - `os_family` (string)
    - `sha256` (string)
  - **`422 Unprocessable Entity`**: `{"error": "<validation error>"}`

### `GET /api/v1/captures`
Lists imported real-device captures, with optional OS-family filtering (`FilterCapturesByOs`).

- **Query Parameters:**
  - `os` (string, optional): case-insensitive exact match filter against `os_family` (`windows`, `macos`, `linux`, or `android`); returns all imported captures when omitted or empty
  - Example: `GET /api/v1/captures?os=windows`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching imported captures
    - `captures` (array of objects):
      - `capture_id` (string)
      - `os_family` (string)
      - `gpu_renderer` (string)
      - `sha256` (string)

### `GET /api/v1/captures/{capture_id}`
Retrieves a single imported real-device capture record by exact `capture_id` (`FindCaptureById`).

- **Path Parameter:** `capture_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `capture_id` (string)
    - `os_family` (string): operating system family (`windows`, `macos`, `linux`, or `android`)
    - `gpu_renderer` (string): OS-coherent GPU/WebGL renderer string
    - `user_agent` (string): real-device user agent string
    - `timezone` (string): IANA timezone string
    - `locale` (string): BCP 47 locale tag
    - `sha256` (string): SHA-256 digest of the stored raw capture JSON
  - **`404 Not Found`**: `{"error": "Capture not found"}`

### `GET /api/v1/captures/summary`
Aggregates imported real-device capture statistics, returning the total capture count, per-OS-family distribution, and distinct GPU/WebGL renderer summary.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_captures` (integer): total count of imported real-device captures
    - `by_os_family` (object): map of operating system family identifiers (e.g., `windows`, `macos`, `linux`, `android`) to integer capture counts
    - `unique_gpu_renderers`: distinct `gpu_renderer` values observed across imported real-device captures

---

## 8. OpenSSL AES-256-GCM Vault, RFC 6238 TOTP & Cookie Parser

### `POST /api/v1/vault/encrypt`
Encrypts an arbitrary UTF-8 plaintext string using OpenSSL **AES-256-GCM** with key derivation via **PBKDF2-HMAC-SHA256** (`200000` iterations).

- **Request JSON:**
  - `plaintext` (string, required)
  - `passphrase` (string, required)
- **Responses:**
  - **`200 OK`**
    - `alg` (string): `"AES-256-GCM"`
    - `kdf` (string): `"PBKDF2-HMAC-SHA256"`
    - `iterations` (integer): `200000`
    - `salt_hex` (string)
    - `iv_hex` (string)
    - `tag_hex` (string)
    - `ciphertext_hex` (string)
  - **`400 Bad Request`**: `{"error": "Missing plaintext or passphrase"}`

### `POST /api/v1/vault/decrypt`
Authenticates and decrypts an AES-256-GCM envelope produced by `/api/v1/vault/encrypt`.

- **Request JSON:**
  - `salt_hex` (string, required)
  - `iv_hex` (string, required)
  - `tag_hex` (string, required)
  - `ciphertext_hex` (string, required)
  - `passphrase` (string, required)
- **Responses:**
  - **`200 OK`**: `{"plaintext": "<decrypted string>"}`
  - **`401 Unauthorized`**: `{"error": "Decryption or GCM authentication failed"}`

### `POST /api/v1/vault/totp`
Generates a local RFC 6238 time-based one-time password (TOTP) from a Base32-encoded shared secret.

- **Request JSON:**
  - `secret` (string, required): Base32-encoded TOTP secret
- **Responses:**
  - **`200 OK`**
    - `code` (string): generated TOTP code
    - `remaining_seconds` (integer): seconds remaining in the current time step
  - **`400 Bad Request`**: `{"error": "<totp validation error>"}`

### `POST /api/v1/vault/parse-cookies`
Parses Netscape HTTP Cookie File (`cookies.txt`) tab-delimited text into structured cookie records (`ParseNetscapeCookies`), skipping blank lines, comments, and malformed entries.

- **Request JSON:**
  - `netscape_text` (string, required): raw Netscape cookie file text
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of parsed cookies
    - `skipped_lines` (integer): number of malformed lines skipped
    - `cookies` (array of objects):
      - `domain` (string)
      - `path` (string)
      - `secure` (boolean)
      - `expires` (integer): Unix epoch expiration timestamp
      - `name` (string)
      - `value` (string)

---

## 9. Encrypted Sync Bundles & Export Manifest

### `POST /api/v1/profiles/export-encrypted`
Serializes all stored profiles into an authenticated OpenSSL **AES-256-GCM** / **PBKDF2-HMAC-SHA256** (`200000` iterations) sync bundle suitable for zero-knowledge transport.

- **Request JSON:**
  - `passphrase` (string, required)
- **Responses:**
  - **`200 OK`**
    - `alg` (string): `"AES-256-GCM"`
    - `kdf` (string): `"PBKDF2-HMAC-SHA256"`
    - `iterations` (integer): `200000`
    - `profile_count` (integer)
    - `salt_hex` (string)
    - `iv_hex` (string)
    - `tag_hex` (string)
    - `ciphertext_hex` (string)
  - **`400 Bad Request`**: `{"error": "<export error>"}`

### `POST /api/v1/profiles/import-encrypted`
Verifies, decrypts, and imports an encrypted profile sync bundle into the local `ProfileStore`.

- **Request JSON:**
  - `salt_hex` (string, required)
  - `iv_hex` (string, required)
  - `tag_hex` (string, required)
  - `ciphertext_hex` (string, required)
  - `passphrase` (string, required)
- **Responses:**
  - **`200 OK`**
    - `imported` (boolean): `true`
    - `imported_count` (integer)
  - **`401 Unauthorized`**: `{"error": "<decryption or authentication error>"}`

### `GET /api/v1/export/manifest`
Builds a deterministic export manifest summarizing stored browser profiles, snapshots, and imported real-device captures alongside its schema version and SHA-256 integrity digest.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `schema_version` (string): export manifest schema version identifier
    - `profile_count` (integer): total count of stored browser profiles
    - `snapshot_count` (integer): total count of snapshots across all stored profiles
    - `capture_count` (integer): total count of imported real-device captures
    - `manifest_sha256` (string): SHA-256 hex digest computed over the deterministic export manifest payload

### `POST /api/v1/bundles/verify`
Verifies the SHA-256 integrity digest of a serialized profile bundle JSON string against an expected hex digest.

- **Request JSON:**
  - `bundle_json` (string, required): serialized JSON bundle payload to hash and verify
  - `expected_sha256` (string, required): expected SHA-256 hex digest to compare against the computed digest
- **Responses:**
  - **`200 OK`**
    - `valid` (boolean): `true` when `computed_sha256` matches `expected_sha256`
    - `computed_sha256` (string): SHA-256 hex digest computed over `bundle_json`
    - `expected_sha256` (string): expected SHA-256 hex digest supplied in the request
    - `byte_length` (integer): byte length of `bundle_json`

---

## 10. SHA-256 Audit Ledger

`prismd` maintains a tamper-evident, hash-chained SHA-256 audit ledger recording lifecycle events (`profile.create`, `profile.clone`, `profile.snapshot`, `engine.register`).

### `GET /api/v1/audit-logs`
Returns the latest 50 entries from the SHA-256 audit ledger along with the live chain verification status.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of returned entries (up to `50`)
    - `chain_valid` (boolean): result of `VerifyChain()`
    - `entries` (array of objects):
      - `seq` (integer): monotonic sequence number
      - `timestamp_utc` (string)
      - `event` (string)
      - `detail` (string)
      - `hash` (string): SHA-256 chain hash

### `GET /api/v1/audit-logs/verify`
Verifies the full SHA-256 hash chain of the audit ledger and reports the host platform name.

- **Request Body:** None
- **Responses:**
  - **`200 OK`** (chain valid): `{"chain_valid": true, "platform": "<platform>"}`
  - **`409 Conflict`** (chain tampered or broken): `{"chain_valid": false, "platform": "<platform>"}`

### `GET /api/v1/audit-logs/summary`
Aggregates audit ledger statistics across up to the latest `10000` entries (`SummarizeAuditLedger`), returning total entry count, live SHA-256 chain validity, the latest entry hash, and per-event occurrence counts.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_entries` (integer): number of summarized ledger entries (up to `10000`)
    - `chain_valid` (boolean): live result of `AuditLedger::VerifyChain()`
    - `latest_hash` (string): SHA-256 chain hash of the most recent entry (empty string `""` when the ledger is empty)
    - `event_counts` (object): map of audit event names (e.g., `profile.create`, `profile.clone`, `profile.snapshot`, `engine.register`) to integer counts

### `GET /api/v1/audit-logs/search`
Searches entries in the SHA-256 audit ledger whose `event` field matches the requested prefix.

- **Query Parameters:**
  - `event` (string, optional): event name prefix to match against each ledger entry's `event` field (e.g., `profile.`, `engine.`); returns all entries when omitted or empty
  - Example: `GET /api/v1/audit-logs/search?event=<prefix>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `count` (integer): number of matching audit ledger entries
    - `entries` (array of objects):
      - `seq` (integer): monotonic sequence number
      - `timestamp_utc` (string)
      - `event` (string)
      - `detail` (string)
      - `hash` (string): SHA-256 chain hash

### `GET /api/v1/audit-logs/export`
Exports entries from the SHA-256 audit ledger as newline-delimited JSON (`ndjson`) alongside the exported entry count, live SHA-256 chain validity, and the SHA-256 digest of the exported payload.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `entry_count` (integer): total number of exported audit ledger entries
    - `chain_valid` (boolean): live result of `AuditLedger::VerifyChain()`
    - `sha256` (string): SHA-256 hex digest computed over the exported `ndjson` payload
    - `ndjson` (string): newline-delimited JSON string containing the serialized audit ledger entries

---

## 11. Storage Budget & Profile Preflight

Added in `v0.1.0-alpha.28` to report on-disk storage utilization inside the daemon data directory and run pre-launch profile readiness checks.

### `GET /api/v1/storage/budget`
Computes on-disk byte usage across profiles, snapshots, audit logs, and other files inside the daemon data directory against a configurable byte budget.

- **Query Parameters:**
  - `budget_bytes` (integer, optional): target storage budget in bytes (default: `536870912`)
  - Example: `GET /api/v1/storage/budget?budget_bytes=536870912`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `budget_bytes` (integer): configured storage budget threshold in bytes
    - `total_bytes` (integer): total on-disk bytes across all files inside the daemon data directory
    - `profiles_bytes` (integer): on-disk bytes used by profile files
    - `snapshots_bytes` (integer): on-disk bytes used by snapshot files
    - `audit_bytes` (integer): on-disk bytes used by audit log files
    - `other_bytes` (integer): on-disk bytes used by other files inside the daemon data directory
    - `file_count` (integer): total number of files counted inside the daemon data directory
    - `profile_count` (integer): total number of stored browser profiles
    - `snapshot_count` (integer): total number of snapshots across all stored profiles
    - `utilization_pct` (number): percentage of `budget_bytes` currently utilized
    - `over_budget` (boolean): `true` when `total_bytes` exceeds `budget_bytes`

### `GET /api/v1/profiles/{profile_id}/preflight`
Runs pre-launch validation checks for `{profile_id}` against the hardware anchor catalog, active proxy relays, and registered engine binaries.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique identifier of the evaluated profile
    - `profile_name` (string): display name of the evaluated profile
    - `anchor_id` (string): hardware anchor identifier assigned to the profile
    - `engine_flavor` (string): engine flavor configured for the profile (e.g., `chromium`, `gecko`)
    - `ready` (boolean): `true` when all pre-launch checks pass and `blockers` is empty
    - `anchor_found` (boolean): `true` when `anchor_id` exists in the hardware anchor catalog
    - `relay_active` (boolean): `true` when an active local proxy relay is running for the profile
    - `engine_registered` (boolean): `true` when a matching engine binary for `engine_flavor` is registered
    - `blockers` (array of strings): blocking pre-launch validation failures preventing launch (empty array `[]` when `ready` is `true`)
    - `warnings` (array of strings): non-blocking pre-launch warnings detected for the profile
  - **`404 Not Found`**: `{"error": "Profile not found"}`

---

## 12. Fleet Hygiene & Snapshot Diff

Added in `v0.1.0-alpha.29` to compute an overall fleet hygiene score and compare two snapshots belonging to the same browser profile.

### `GET /api/v1/fleet/hygiene`
Computes a `0..100` fleet hygiene score and `A..F` letter grade from active profile anchor validity, proxy relay coverage, and SHA-256 audit chain integrity.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `score` (integer): fleet hygiene score in the range `0..100`
    - `grade` (string): letter grade (`A` through `F`) derived from `score`
    - `total_profiles` (integer): total number of active browser profiles evaluated
    - `valid_anchor_profiles` (integer): number of active profiles with a valid hardware anchor in the anchor catalog
    - `proxied_profiles` (integer): number of active profiles covered by an active local proxy relay
    - `audit_chain_valid` (boolean): live SHA-256 audit ledger chain integrity status
    - `recommendations` (array of strings): actionable recommendations to improve fleet hygiene (empty array `[]` when no issues are found)

### `GET /api/v1/profiles/{profile_id}/snapshots/diff`
Compares two snapshots of `{profile_id}` specified by query parameters `a` and `b`, reporting whether they are identical and detailing any differing fields.

- **Path Parameter:** `profile_id` (string)
- **Query Parameters:**
  - `a` (string, required): first snapshot ID (`<snap_a>`)
  - `b` (string, required): second snapshot ID (`<snap_b>`)
  - Example: `GET /api/v1/profiles/{profile_id}/snapshots/diff?a=<snap_a>&b=<snap_b>`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique identifier of the owning profile
    - `snapshot_a_id` (string): identifier of the first compared snapshot
    - `snapshot_b_id` (string): identifier of the second compared snapshot
    - `identical` (boolean): `true` when `changed_fields` is empty
    - `changed_fields` (array of strings): list of field names that differ between snapshot `a` and snapshot `b`
    - `changes` (array of objects): per-field diff entries describing each difference between snapshot `a` and snapshot `b`
  - **`400 Bad Request`**: `{"error": "<missing query parameter error>"}` (returned when `a` or `b` query parameter is missing)
  - **`404 Not Found`**: `{"error": "<profile or snapshot not found error>"}` (returned when `{profile_id}` or either snapshot `a` or `b` is not found)

---

## 13. Anchor Coverage Matrix & Audit Chain Verification

Added in `v0.1.0-alpha.30` to report an OS × GPU-vendor hardware anchor coverage matrix cross-referenced with active profile bindings and return structured SHA-256 audit log hash-chain verification telemetry.

### `GET /api/v1/anchors/matrix`
Builds an OS × GPU-vendor hardware anchor coverage matrix across the built-in hardware anchor catalog and cross-references it with active browser profile bindings.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of built-in OS-coherent hardware anchors in the catalog
    - `total_active_profiles` (integer): total number of active browser profiles evaluated
    - `bound_active_profiles` (integer): number of active profiles bound to a recognized hardware anchor in the catalog
    - `unbound_active_profiles` (integer): number of active profiles not bound to a recognized hardware anchor in the catalog
    - `rows` (array of objects): per-(OS family × GPU vendor) coverage matrix entries summarizing anchor availability and active profile bindings for each cell

### `GET /api/v1/audit-logs/verify`
Verifies the full SHA-256 audit log hash chain from genesis through the latest entry and returns structured chain integrity and event telemetry.

- **Request Body:** None
- **Responses:**
  - **`200 OK`** (chain valid) / **`409 Conflict`** (chain tampered or broken)
    - `chain_valid` (boolean): live result of full SHA-256 audit log hash-chain verification (`true` on `200 OK`, `false` on `409 Conflict`)
    - `total_entries` (integer): total number of entries verified in the SHA-256 audit log
    - `first_timestamp` (string): UTC timestamp of the earliest audit log entry (empty string `""` when the ledger is empty)
    - `last_timestamp` (string): UTC timestamp of the most recent audit log entry (empty string `""` when the ledger is empty)
    - `head_hash` (string): SHA-256 hash of the head (latest) entry in the audit chain (empty string `""` when the ledger is empty)
    - `distinct_event_types` (integer): count of distinct audit event types observed across the verified ledger
    - `event_type_counts` (object): map of audit event type names to their integer occurrence counts

---

## 14. Profile Clone Plan & Proxy Relay Health

Added in `v0.1.0-alpha.31` to generate dry-run profile cloning plans with unique profile names and distinct same-OS hardware anchor recommendations, and to audit active proxy relays for orphaned profile bindings, port conflicts, authentication coverage, and scheme breakdown.

### `GET /api/v1/profiles/{profile_id}/clone-plan`
Generates a dry-run cloning plan for `{profile_id}` with unique profile names and distinct same-OS hardware anchor recommendations.

- **Path Parameter:** `profile_id` (string)
- **Query Parameters:**
  - `count` (integer, optional): requested number of clone slots to plan (clamped to supported bounds; e.g., `count=3`)
  - Example: `GET /api/v1/profiles/{profile_id}/clone-plan?count=3`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `source_profile_id` (string): unique identifier of the source profile being cloned
    - `source_name` (string): display name of the source profile
    - `source_anchor_id` (string): hardware anchor identifier assigned to the source profile
    - `source_os_family` (string): OS family of the source profile's hardware anchor
    - `requested_count` (integer): number of clones requested via the `count` query parameter
    - `clamped_count` (integer): effective number of planned clone slots after clamping to supported bounds
    - `slots` (array of objects): planned clone slot entries proposing unique profile names and distinct same-OS hardware anchor recommendations
    - `warnings` (array of strings): non-blocking warnings generated while building the cloning plan (empty array `[]` when no warnings are present)
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/proxies/health`
Audits active proxy relays for orphaned profile bindings, port conflicts, authentication coverage, and scheme breakdown.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `status` (string): overall proxy relay health status
    - `total_relays` (integer): total number of active proxy relays audited
    - `healthy_relays` (integer): number of active proxy relays passing health checks
    - `orphaned_relays` (integer): number of active proxy relays bound to missing or deleted profiles
    - `authenticated_relays` (integer): number of active proxy relays configured with upstream authentication
    - `unauthenticated_relays` (integer): number of active proxy relays without upstream authentication
    - `port_conflicts` (integer): count of detected local listen port conflicts across active proxy relays
    - `by_scheme` (object): map of upstream proxy schemes (e.g., `http`, `https`, `socks5`) to their integer relay counts
    - `issues` (array of strings): detected proxy relay health issues such as orphaned bindings or port conflicts (empty array `[]` when all relays are healthy)

---

## 15. Profile Export Plan & Fleet Timeline

Added in `v0.1.0-alpha.32` to compute a deterministic pre-export summary for an encrypted profile bundle and return a reverse-chronological operational timeline from the hash-chained SHA-256 audit ledger.

### `GET /api/v1/profiles/{profile_id}/export-plan`
Computes a deterministic pre-export summary for a profile bundle belonging to `{profile_id}`, including payload size estimation, encryption parameters, active relay status, and any pre-export warnings.

- **Path Parameter:** `profile_id` (string)
- **Query Parameters:**
  - `include_snapshots` (boolean, optional): whether to include profile snapshots in the pre-export payload calculation (default `true`; e.g., `include_snapshots=true` or `include_snapshots=false`)
  - Example: `GET /api/v1/profiles/{profile_id}/export-plan?include_snapshots=true`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique identifier of the profile being planned for export
    - `profile_name` (string): display name of the profile
    - `anchor_id` (string): hardware anchor identifier assigned to the profile
    - `engine_flavor` (string): browser engine flavor configured for the profile
    - `include_snapshots` (boolean): effective flag indicating whether snapshots are included in the export plan
    - `snapshot_count` (integer): number of profile snapshots counted in the export plan (`0` when `include_snapshots` is `false` or no snapshots exist)
    - `tag_count` (integer): number of tags attached to the profile
    - `has_active_relay` (boolean): `true` when an active local proxy relay is running for the profile
    - `estimated_payload_bytes` (integer): deterministic estimated byte size of the serialized profile bundle payload
    - `encryption_cipher` (string): authenticated encryption cipher used for bundle export (e.g., `"AES-256-GCM"`)
    - `kdf` (string): key derivation function used for bundle export (e.g., `"PBKDF2-HMAC-SHA256"`)
    - `warnings` (array of strings): non-blocking pre-export warnings detected for the profile bundle (empty array `[]` when no warnings are present)
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/fleet/timeline`
Returns a reverse-chronological operational timeline from the hash-chained SHA-256 audit ledger, along with live chain integrity status and event counts.

- **Query Parameters:**
  - `limit` (integer, optional): maximum number of timeline events to return (default `50`; e.g., `limit=50`)
  - Example: `GET /api/v1/fleet/timeline?limit=50`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_events` (integer): total number of operational events stored in the hash-chained audit ledger
    - `returned_events` (integer): number of events returned in the `events` array after applying `limit`
    - `limit` (integer): effective maximum event limit applied to the timeline response
    - `chain_valid` (boolean): live SHA-256 audit ledger hash-chain verification status
    - `events` (array of objects): reverse-chronological list of operational timeline entries from the hash-chained audit ledger

---

## 16. Profile Health Score & Capture Matrix

Added in `v0.1.0-alpha.33` to compute a per-profile 0..100 health score and A..F grade across anchor validity, proxy relay coverage, snapshot presence, and engine registration, and to return a cross-tabulated OS × GPU-vendor distribution of the real-device capture corpus.

### `GET /api/v1/profiles/{profile_id}/health-score`
Computes a per-profile 0..100 health score and A..F grade for `{profile_id}` across anchor validity, proxy relay coverage, snapshot presence, and engine registration.

- **Path Parameter:** `profile_id` (string)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique identifier of the evaluated profile
    - `profile_name` (string): display name of the evaluated profile
    - `score` (integer): computed per-profile health score on a `0..100` scale
    - `grade` (string): letter grade (`"A"` through `"F"`) derived from `score`
    - `anchor_valid` (boolean): `true` when the profile's assigned hardware anchor is present and valid in the built-in catalog
    - `relay_active` (boolean): `true` when an active local proxy relay is running for the profile
    - `has_snapshot` (boolean): `true` when at least one profile snapshot exists for the profile
    - `engine_registered` (boolean): `true` when the profile's configured browser engine flavor is registered with `prismd`
    - `factors` (array of objects): per-factor health evaluation breakdown across anchor validity, proxy relay coverage, snapshot presence, and engine registration
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/captures/matrix`
Returns a cross-tabulated OS × GPU-vendor distribution of the real-device capture corpus.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_captures` (integer): total number of imported real-device captures in the corpus
    - `os_count` (integer): number of distinct operating system families observed across the capture corpus
    - `vendor_count` (integer): number of distinct GPU vendors observed across the capture corpus
    - `by_os` (object): map of operating system family identifiers to integer capture counts
    - `by_vendor` (object): map of GPU vendor identifiers to integer capture counts
    - `cells` (array of objects): cross-tabulated `(OS × GPU vendor)` distribution entries for the real-device capture corpus

---

## 17. Tag Matrix & Fleet Compliance

Added in `v0.1.0-alpha.34` to summarize active profiles by group name and tag usage, and to evaluate 4 deterministic fleet compliance invariants across audit chain integrity, profile anchor coverage, proxy relay bindings, and profile name uniqueness.

### `GET /api/v1/tags/matrix`
Summarizes active profiles by group name and tag usage.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active profiles included in the summary
    - `tagged_profiles` (integer): number of active profiles with at least one tag assigned
    - `untagged_profiles` (integer): number of active profiles with no tags assigned
    - `group_count` (integer): number of distinct profile group names observed across active profiles
    - `tag_count` (integer): number of distinct tags observed across active profiles
    - `by_group` (object): map of group names to integer active profile counts
    - `by_tag` (object): map of tag names to integer active profile counts

### `GET /api/v1/fleet/compliance`
Evaluates 4 deterministic fleet compliance invariants (`AUDIT_CHAIN_INTACT`, `ALL_PROFILES_ANCHORED`, `ZERO_ORPHANED_RELAYS`, and `ZERO_DUPLICATE_NAMES`) and returns the aggregate compliance status and per-check breakdown.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `compliant` (boolean): `true` when all evaluated fleet compliance invariants pass (`failed_checks == 0`)
    - `total_checks` (integer): total number of deterministic fleet compliance invariants evaluated (`4`)
    - `passed_checks` (integer): number of compliance invariants that passed
    - `failed_checks` (integer): number of compliance invariants that failed
    - `checks` (array of objects): per-invariant evaluation entries covering `AUDIT_CHAIN_INTACT`, `ALL_PROFILES_ANCHORED`, `ZERO_ORPHANED_RELAYS`, and `ZERO_DUPLICATE_NAMES`

---

## 18. Fleet Capacity & Engine Matrix

Added in `v0.1.0-alpha.35` to compute fleet capacity headroom across active profiles, proxy relays, snapshots, and unused hardware anchors, and to cross-tabulate active profiles and registered engine binaries by engine flavor.

### `GET /api/v1/fleet/capacity`
Computes fleet capacity headroom across active profiles, proxy relays, snapshots, and unused hardware anchors against configurable profile and relay limits.

- **Query Parameters:**
  - `max_profiles` (integer, optional): configured maximum active profile capacity limit (default `250`; e.g., `max_profiles=250`)
  - `max_relays` (integer, optional): configured maximum active proxy relay capacity limit (default `100`; e.g., `max_relays=100`)
  - Example: `GET /api/v1/fleet/capacity?max_profiles=250&max_relays=100`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `active_profiles` (integer): current number of active profiles in the fleet
    - `max_profiles` (integer): effective maximum active profile capacity limit applied to the calculation
    - `profile_headroom` (integer): remaining active profile capacity before reaching `max_profiles`
    - `active_relays` (integer): current number of active local proxy relays running in the fleet
    - `max_relays` (integer): effective maximum active proxy relay capacity limit applied to the calculation
    - `relay_headroom` (integer): remaining active proxy relay capacity before reaching `max_relays`
    - `total_snapshots` (integer): total number of profile snapshots stored across the fleet
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `unused_anchors` (integer): number of hardware anchors not currently assigned to any active profile
    - `saturated` (boolean): `true` when fleet capacity is saturated across profile or proxy relay limits

### `GET /api/v1/engines/matrix`
Cross-tabulates active profiles and registered engine binaries by engine flavor.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active profiles included in the engine matrix
    - `total_registered_engines` (integer): total number of browser engine binaries registered with `prismd`
    - `flavors` (array of objects): per-engine-flavor cross-tabulation entries summarizing active profiles and registered engine binaries

---

## 19. Snapshot Coverage & Vault Status

Added in `v0.1.0-alpha.36` to aggregate snapshot coverage across all active profiles and to report cryptographic vault health and on-disk file inventory.

### `GET /api/v1/snapshots/summary`
Aggregates snapshot coverage across all active profiles, including per-profile snapshot counts and the earliest and latest snapshot timestamps.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active (non-deleted) profiles evaluated
    - `profiles_with_snapshots` (integer): number of active profiles with at least one snapshot stored
    - `profiles_without_snapshots` (integer): number of active profiles with no snapshots stored
    - `total_snapshots` (integer): total number of snapshots stored across all active profiles
    - `max_snapshots_per_profile` (integer): highest snapshot count observed on any single active profile
    - `oldest_snapshot_at` (string): timestamp of the earliest snapshot across active profiles (empty string `""` when no snapshots exist)
    - `newest_snapshot_at` (string): timestamp of the most recent snapshot across active profiles (empty string `""` when no snapshots exist)
    - `by_profile` (object): map of active profile IDs to integer snapshot counts

### `GET /api/v1/vault/status`
Reports cryptographic vault health, active cipher and KDF parameters, and on-disk file inventory for the daemon data directory.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `status` (string): vault readiness state (`"ready"` when the data directory exists, `"uninitialized"` otherwise)
    - `cipher` (string): authenticated encryption cipher used by the cryptographic vault (`"AES-256-GCM"`)
    - `kdf` (string): key derivation function used by the cryptographic vault (`"PBKDF2-HMAC-SHA256"`)
    - `key_bits` (integer): symmetric encryption key length in bits (`256`)
    - `data_dir_exists` (boolean): `true` when the configured daemon data directory exists on disk
    - `profiles_db_present` (boolean): `true` when a profile store file is present under the data directory
    - `audit_log_present` (boolean): `true` when an audit ledger file is present under the data directory
    - `encrypted_file_count` (integer): total number of regular files inventoried under the vault data directory
    - `total_vault_bytes` (integer): cumulative size in bytes of all regular files inventoried under the vault data directory

---

## 20. Profile Activity & Fleet Alerts

Added in `v0.1.0-alpha.37` to return reverse-chronological audit events referencing a specific profile and to aggregate prioritized operational alerts across audit chain integrity, hardware anchors, snapshots, and proxy relays.

### `GET /api/v1/profiles/{profile_id}/activity`
Returns reverse-chronological audit events from the hash-chained SHA-256 audit ledger referencing `{profile_id}`, along with matching event counts and the most recent event timestamp.

- **Path Parameter:** `profile_id` (string)
- **Query Parameters:**
  - `limit` (integer, optional): maximum number of matching audit events to return (default `50`; e.g., `limit=50`)
  - Example: `GET /api/v1/profiles/{profile_id}/activity?limit=50`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `profile_id` (string): unique identifier of the queried profile
    - `profile_name` (string): display name of the queried profile
    - `total_matching_events` (integer): total number of audit ledger events referencing the profile
    - `returned_events` (integer): number of events returned in the `events` array after applying `limit`
    - `limit` (integer): effective maximum event limit applied to the activity response
    - `last_event_at` (string): timestamp of the most recent audit event referencing the profile (empty string `""` when no matching events exist)
    - `events` (array of objects): reverse-chronological list of audit ledger entries referencing the profile
  - **`404 Not Found`**: `{"error": "Profile not found"}`

### `GET /api/v1/fleet/alerts`
Aggregates prioritized operational alerts across audit chain integrity, hardware anchors, snapshots, and proxy relays, returning the overall alert status, per-severity counts, and alert entries.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `status` (string): aggregate fleet alert status derived from active alerts
    - `total_alerts` (integer): total number of operational alerts aggregated across the fleet
    - `critical_count` (integer): number of critical-severity operational alerts
    - `warning_count` (integer): number of warning-severity operational alerts
    - `info_count` (integer): number of informational operational alerts
    - `alerts` (array of objects): prioritized list of operational alert entries across audit chain integrity, hardware anchors, snapshots, and proxy relays

---

## 21. Fleet Inventory & Anchor Diversity

Added in `v0.1.0-alpha.38` to return a consolidated single-call inventory of all active profiles and to measure hardware anchor distribution and reuse across active profiles.

### `GET /api/v1/fleet/inventory`
Returns a consolidated single-call inventory of all active profiles, including their hardware anchor validity, group metadata, snapshot counts, and local proxy relay status.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active (non-deleted) profiles included in the fleet inventory
    - `total_snapshots` (integer): total number of profile snapshots stored across all active profiles
    - `total_active_relays` (integer): total number of active local proxy relays currently running in the fleet
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `items` (array of objects): consolidated per-profile inventory entries containing profile metadata, anchor validity, group metadata, snapshot count, and local proxy relay status

### `GET /api/v1/anchors/diversity`
Measures hardware anchor distribution and reuse across active profiles, reporting distinct anchor and OS family coverage, maximum reuse concentration, diversity ratio, and detected anchor collisions.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `active_profiles` (integer): total number of active profiles evaluated for hardware anchor distribution
    - `distinct_anchors_used` (integer): number of distinct hardware anchors assigned across active profiles
    - `distinct_os_families_used` (integer): number of distinct operating system families represented across active profile anchors
    - `max_profiles_on_same_anchor` (integer): highest number of active profiles sharing the same hardware anchor
    - `diversity_ratio` (number): ratio of distinct hardware anchors used to active profiles
    - `collisions_detected` (boolean): `true` when two or more active profiles share the same hardware anchor
    - `overused_anchors` (array of objects): list of hardware anchors assigned to multiple active profiles, with per-anchor reuse details

---

## 22. Security Posture & Safety Diagnostics

Added in `v0.1.0-alpha.39` to evaluate daemon security controls and to report C++20 RAII/memory-safety and bounded-capacity invariants.

### `GET /api/v1/security/posture`
Evaluates daemon security controls (loopback binding, anti-DNS-rebinding and anti-CSRF guards, SHA-256 audit chain integrity, vault directory readiness, and zero orphaned proxy relays) and returns an aggregate posture score, grade, boolean control flags, and per-control evaluation entries.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `score` (integer): aggregate security posture score computed across evaluated daemon security controls
    - `grade` (string): letter grade derived from the aggregate security posture score
    - `loopback_only` (boolean): `true` when `prismd` is strictly bound to the `127.0.0.1` loopback interface
    - `anti_dns_rebinding` (boolean): `true` when anti-DNS-rebinding `Host` header validation (`403 Forbidden`) is enforced
    - `anti_csrf` (boolean): `true` when anti-CSRF `Sec-Fetch-Site` header validation (`403 Forbidden`) is enforced
    - `audit_chain_valid` (boolean): `true` when the SHA-256 hash-chained audit ledger verifies cleanly
    - `vault_encrypted` (boolean): `true` when the cryptographic vault directory is ready and encrypted storage is active
    - `orphaned_relays` (integer): number of orphaned local proxy relays detected outside active profile bindings (`0` when clean)
    - `controls` (array of objects): per-control evaluation entries detailing each security control check and its current status

### `GET /api/v1/diagnostics/safety`
Reports C++20 RAII/memory-safety and bounded-capacity invariants alongside live runtime counters for active profiles, stored snapshots, and active local proxy relays.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `status` (string): aggregate safety invariant status reported by the daemon
    - `cpp_standard` (string): C++ language standard used to compile `prismd` (e.g., `"C++20"`)
    - `raii_enforced` (boolean): `true` when RAII ownership and deterministic resource-cleanup invariants are enforced across daemon subsystems
    - `werror_clean` (boolean): `true` when the daemon is built under strict warning-as-error compiler flags (`-Wall -Wextra -Wpedantic -Werror`)
    - `bounded_limits_ok` (boolean): `true` when all bounded-capacity limits across profiles, snapshots, and local proxy relays are within configured thresholds
    - `active_profiles` (integer): current number of active (non-deleted) profiles managed by `prismd`
    - `total_snapshots` (integer): total number of profile snapshots currently stored across active profiles
    - `active_relays` (integer): current number of active local proxy relays currently running in `prismd`
    - `invariants` (array of objects): per-invariant evaluation entries detailing each C++20 RAII/memory-safety and bounded-capacity check

---

## 23. System Manifest & Proxy Coverage Audit

Added in `v0.1.0-alpha.40` to return the daemon release and locked-architecture runtime manifest and to audit proxy relay coverage across all active profiles.

### `GET /api/v1/system/manifest`
Returns the daemon release and locked-architecture runtime manifest, including compiler and license metadata, runtime dependency and injection invariants, live resource counts, and SHA-256 audit chain integrity status.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `version` (string): current `prismd` daemon release version string (e.g., `"0.1.0-alpha.40"`)
    - `architecture` (string): locked native architecture identifier for the Prism Browser runtime
    - `license` (string): SPDX license expression for the daemon and engine (`"MIT OR Apache-2.0"`)
    - `cpp_standard` (string): C++ language standard used to compile `prismd` (e.g., `"C++20"`)
    - `python_runtime_dependency` (boolean): `false`, confirming zero Python dependency in shipped end-user runtime binaries
    - `js_injection_enabled` (boolean): `false`, confirming zero JavaScript injection in the native engine and daemon runtime
    - `active_profiles` (integer): current number of active (non-deleted) profiles managed by `prismd`
    - `total_snapshots` (integer): total number of profile snapshots currently stored across active profiles
    - `active_relays` (integer): current number of active local proxy relays currently running in `prismd`
    - `builtin_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `audit_chain_valid` (boolean): `true` when the SHA-256 hash-chained audit ledger verifies cleanly

### `GET /api/v1/proxies/audit`
Audits proxy relay coverage across all active profiles, reporting proxied versus direct profile counts, coverage percentage, relay authentication breakdown, and any active profiles operating without proxy relay protection.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active (non-deleted) profiles evaluated for proxy relay coverage
    - `proxied_profiles` (integer): number of active profiles routed through an active local proxy relay
    - `direct_profiles` (integer): number of active profiles operating without a local proxy relay (direct connection)
    - `coverage_pct` (number): percentage of active profiles covered by an active local proxy relay (`0.0` to `100.0`)
    - `authenticated_relays` (integer): number of active local proxy relays configured with upstream proxy authentication
    - `unauthenticated_relays` (integer): number of active local proxy relays operating without upstream proxy authentication
    - `unprotected_profile_ids` (array of strings): list of active profile IDs currently operating without an active local proxy relay

---

## 24. Fleet Health Scorecard & Anchor OS Summary

Added in `v0.1.0-alpha.41` to rank all active profiles by their 0..100 health score and to summarize built-in hardware anchors by OS family with percentage share and distinct GPU renderer counts.

### `GET /api/v1/fleet/scorecard`
Ranks all active profiles by their 0..100 health score, returning the fleet average score, grade distribution, highest-scoring profiles, and profiles needing attention.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active (non-deleted) profiles evaluated for the fleet health scorecard
    - `average_score` (number): mean 0..100 health score across all active profiles
    - `grade_distribution` (object): distribution of active profile counts grouped by letter grade
    - `top_profiles` (array of objects): ranked list of highest-scoring active profiles with their health score metadata
    - `needs_attention` (array of objects): list of lower-scoring active profiles flagged for remediation or operational attention

### `GET /api/v1/anchors/os-summary`
Summarizes built-in hardware anchors by operating system family, reporting total catalog anchors alongside per-OS family counts, percentage share, and distinct GPU renderer counts.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `os_families` (array of objects): per-OS family summary entries reporting anchor counts, percentage share of the catalog, and distinct GPU renderer counts

---

## 25. Fleet Launch Readiness Matrix & Audit Ledger Statistics

Added in `v0.1.0-alpha.42` to aggregate preflight launch readiness across all active profiles and to compute per-day and per-event-type statistics across the SHA-256 hash-chained audit ledger.

### `GET /api/v1/fleet/readiness-matrix`
Aggregates preflight launch readiness across all active profiles, returning ready versus blocked profile counts, overall readiness percentage, blocker and warning breakdowns, and the list of blocked profile IDs.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_active_profiles` (integer): total number of active (non-deleted) profiles evaluated for preflight launch readiness
    - `ready_profiles` (integer): number of active profiles that pass preflight launch checks without blockers
    - `blocked_profiles` (integer): number of active profiles currently blocked from launch by one or more preflight blockers
    - `readiness_pct` (number): percentage of active profiles ready for launch (`0.0` to `100.0`)
    - `blocker_counts` (object): map of preflight blocker identifiers to the count of active profiles affected by each blocker
    - `warning_counts` (object): map of preflight warning identifiers to the count of active profiles reporting each warning
    - `blocked_profile_ids` (array of strings): list of active profile IDs currently blocked from launch

### `GET /api/v1/audit-logs/stats`
Computes per-day and per-event-type statistics across the SHA-256 hash-chained audit ledger, including entry totals, chain verification status, distinct day and event-type counts, and the most frequent event type.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_entries` (integer): total number of entries recorded in the hash-chained audit ledger
    - `chain_valid` (boolean): `true` when the SHA-256 hash-chained audit ledger verifies cleanly
    - `distinct_days` (integer): number of distinct calendar days represented across recorded audit ledger entries
    - `distinct_event_types` (integer): number of distinct audit event types present in the ledger
    - `most_frequent_event` (string): event type with the highest occurrence count in the audit ledger (or empty string when no entries exist)
    - `by_day` (object): per-day breakdown of audit entry counts keyed by calendar date (`YYYY-MM-DD`)
    - `by_event_type` (object): per-event-type breakdown of audit entry counts keyed by event type name

---

## 26. Fleet Sync Status & Anchor GPU Summary

Added in `v0.1.0-alpha.43` to report encrypted-sync readiness across all active profiles and to summarize built-in hardware anchors by GPU vendor and graphics backend.

### `GET /api/v1/fleet/sync-status`
Aggregates encrypted-sync readiness across all active profiles, returning profile and snapshot totals, sync-ready versus needs-snapshot counts, overall sync readiness percentage, recent sync audit event count, and per-profile sync readiness details.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for sync readiness
    - `sync_ready_count` (integer): number of active profiles that have at least one snapshot and are ready for encrypted sync
    - `needs_snapshot_count` (integer): number of active profiles that require a snapshot before encrypted sync
    - `total_snapshots` (integer): total number of profile snapshots currently stored across active profiles
    - `recent_sync_audit_events` (integer): count of recent sync-related audit events recorded in the hash-chained audit ledger
    - `sync_readiness_pct` (number): percentage of active profiles ready for encrypted sync (`0.0` to `100.0`)
    - `profiles` (array of objects): per-profile sync readiness entries detailing each active profile's snapshot and sync-readiness state

### `GET /api/v1/anchors/gpu-summary`
Summarizes built-in hardware anchors by GPU vendor and graphics backend, reporting total catalog anchors, distinct vendor and backend counts, and grouped breakdowns for each vendor and backend.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `unique_gpu_vendors` (integer): number of distinct GPU vendors represented across the built-in hardware anchor catalog
    - `unique_backends` (integer): number of distinct graphics backends represented across the built-in hardware anchor catalog
    - `by_vendor` (array of objects): per-GPU-vendor summary entries grouping built-in hardware anchors by vendor
    - `by_backend` (array of objects): per-graphics-backend summary entries grouping built-in hardware anchors by backend

---

## 27. Proxy Protocol Summary & Snapshot Age Report

Added in `v0.1.0-alpha.44` to summarize proxy protocol distribution and local relay coverage across all active profiles and to report snapshot coverage and age metadata across the profile fleet.

### `GET /api/v1/proxies/protocol-summary`
Summarizes proxy configuration and local relay coverage across all active profiles, reporting profile proxy assignment counts, active local relays, relay coverage percentage, and a breakdown grouped by proxy protocol.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for proxy protocol coverage
    - `profiles_with_proxy` (integer): number of active profiles configured with a proxy
    - `profiles_without_proxy` (integer): number of active profiles operating without a configured proxy
    - `active_relays` (integer): current number of active local proxy relays running in `prismd`
    - `relay_coverage_pct` (number): percentage of active profiles covered by an active local proxy relay (`0.0` to `100.0`)
    - `by_protocol` (array of objects): per-protocol summary entries grouping active profiles by configured proxy protocol

### `GET /api/v1/snapshots/age-report`
Reports snapshot coverage and age metadata across all active profiles, returning profile snapshot adoption counts, total stored snapshots, overall snapshot coverage percentage, and per-profile snapshot age details.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for snapshot coverage
    - `profiles_with_snapshots` (integer): number of active profiles that have at least one stored snapshot
    - `profiles_without_snapshots` (integer): number of active profiles with no stored snapshots
    - `total_snapshots` (integer): total number of profile snapshots currently stored across active profiles
    - `coverage_pct` (number): percentage of active profiles that have at least one stored snapshot (`0.0` to `100.0`)
    - `profiles` (array of objects): per-profile snapshot age entries detailing each active profile's snapshot count and age metadata

---

## 28. Fleet Engine Distribution & Anchor Locale Summary

Added in `v0.1.0-alpha.45` to report browser engine flavor distribution across all active profiles and to summarize built-in hardware anchors by locale and timezone.

### `GET /api/v1/fleet/engine-distribution`
Summarizes browser engine flavor distribution across all active profiles, reporting profile totals, distinct engine counts, Chromium and Gecko profile counts, the dominant engine flavor, and a breakdown grouped by engine.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for engine distribution
    - `unique_engines` (integer): number of distinct normalized engine flavors represented across active profiles
    - `chromium_count` (integer): number of active profiles configured with the `chromium` engine flavor
    - `gecko_count` (integer): number of active profiles configured with the `gecko` engine flavor
    - `dominant_engine` (string): engine flavor with the highest active profile count (or `"none"` when no active profiles exist)
    - `by_engine` (array of objects): per-engine summary entries grouping active profiles by normalized engine flavor with count and percentage share

### `GET /api/v1/anchors/locale-summary`
Summarizes built-in hardware anchors by locale and timezone, reporting total catalog anchors, distinct locale and timezone counts, and grouped breakdowns for each locale and timezone.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `unique_locales` (integer): number of distinct locales represented across the built-in hardware anchor catalog
    - `unique_timezones` (integer): number of distinct timezones represented across the built-in hardware anchor catalog
    - `by_locale` (array of objects): per-locale summary entries grouping built-in hardware anchors by locale
    - `by_timezone` (array of objects): per-timezone summary entries grouping built-in hardware anchors by timezone

---

## 29. Fleet Tag Summary & Anchor Screen Summary

Added in `v0.1.0-alpha.46` to report tag adoption and distribution across all active profiles and to summarize built-in hardware anchors by screen resolution and device pixel ratio (DPR).

### `GET /api/v1/fleet/tag-summary`
Summarizes tag usage and coverage across all active profiles, reporting profile totals, tagged versus untagged profile counts, distinct tag count, overall tag coverage percentage, and the most frequently assigned tags.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for tag coverage
    - `tagged_profiles` (integer): number of active profiles that have at least one tag assigned
    - `untagged_profiles` (integer): number of active profiles with no tags assigned
    - `unique_tags` (integer): number of distinct tags represented across active profiles
    - `tag_coverage_pct` (number): percentage of active profiles that have at least one tag assigned (`0.0` to `100.0`)
    - `top_tags` (array of objects): ranked summary entries for the most frequently used tags across active profiles

### `GET /api/v1/anchors/screen-summary`
Summarizes built-in hardware anchors by screen resolution and device pixel ratio (DPR), reporting total catalog anchors, distinct resolution and DPR counts, and grouped breakdowns for each resolution and DPR.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `unique_resolutions` (integer): number of distinct screen resolutions represented across the built-in hardware anchor catalog
    - `unique_dprs` (integer): number of distinct device pixel ratios (DPRs) represented across the built-in hardware anchor catalog
    - `by_resolution` (array of objects): per-resolution summary entries grouping built-in hardware anchors by screen resolution
    - `by_dpr` (array of objects): per-DPR summary entries grouping built-in hardware anchors by device pixel ratio

---

## 30. Fleet Anchor Coverage & Audit Log Actors

Added in `v0.1.0-alpha.47` to report hardware anchor validity and catalog coverage across all active profiles and to summarize hash-chained audit log activity by actor and action.

### `GET /api/v1/fleet/anchor-coverage`
Summarizes hardware anchor assignment validity and catalog utilization across all active profiles, reporting profile totals, valid versus missing anchor counts, distinct anchors used, built-in catalog size, overall valid coverage percentage, and the most frequently assigned anchors.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for hardware anchor coverage
    - `profiles_with_valid_anchor` (integer): number of active profiles assigned a hardware anchor present in the built-in catalog
    - `profiles_with_missing_anchor` (integer): number of active profiles without a valid catalog hardware anchor
    - `unique_anchors_used` (integer): number of distinct hardware anchors referenced across active profiles
    - `catalog_anchor_count` (integer): total number of hardware anchors available in the built-in catalog
    - `valid_coverage_pct` (number): percentage of active profiles assigned a valid catalog hardware anchor (`0.0` to `100.0`)
    - `top_anchors` (array of objects): ranked summary entries for the most frequently assigned hardware anchors across active profiles, each containing `anchor_id` (string), `count` (integer), and `percentage` (number)

### `GET /api/v1/audit-logs/actors`
Summarizes activity in the hash-chained audit ledger by actor and action, reporting total recorded events, distinct actor and action counts, and grouped breakdowns for each actor and action.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_events` (integer): total number of audit events recorded in the hash-chained audit ledger
    - `unique_actors` (integer): number of distinct actors represented across recorded audit events
    - `unique_actions` (integer): number of distinct actions represented across recorded audit events
    - `by_actor` (array of objects): per-actor summary entries grouping recorded audit events by actor, each containing `name` (string), `count` (integer), and `percentage` (number)
    - `by_action` (array of objects): per-action summary entries grouping recorded audit events by action, each containing `name` (string), `count` (integer), and `percentage` (number)

---

## 31. Fleet Proxy Health & Anchor CPU Summary

Added in `v0.1.0-alpha.48` to report proxy relay health across all active profiles and to summarize built-in hardware anchors by CPU core count and system memory.

### `GET /api/v1/fleet/proxy-health`
Summarizes proxy configuration and local relay health across all active profiles, reporting profile totals, proxy-configured versus direct profile counts, active versus inactive relay counts, overall active relay coverage percentage, and per-profile proxy health details.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for proxy health
    - `profiles_with_proxy` (integer): number of active profiles configured with a proxy
    - `profiles_with_active_relay` (integer): number of proxy-configured active profiles backed by an active local proxy relay
    - `profiles_with_inactive_relay` (integer): number of proxy-configured active profiles whose local proxy relay is currently inactive
    - `direct_profiles` (integer): number of active profiles operating directly without a configured proxy
    - `active_relay_coverage_pct` (number): percentage of active profiles covered by an active local proxy relay (`0.0` to `100.0`)
    - `profiles` (array of objects): per-profile proxy health entries detailing each active profile's proxy configuration and local relay status

### `GET /api/v1/anchors/cpu-summary`
Summarizes built-in hardware anchors by CPU core count and system memory size, reporting total catalog anchors, distinct core count and memory size counts, and grouped breakdowns for each core count and memory size.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of hardware anchors available in the built-in catalog
    - `unique_core_counts` (integer): number of distinct CPU core counts represented across the built-in hardware anchor catalog
    - `unique_memory_gb` (integer): number of distinct system memory sizes (in GB) represented across the built-in hardware anchor catalog
    - `by_cores` (array of objects): per-core-count summary entries grouping built-in hardware anchors by CPU core count, each containing `label` (string), `count` (integer), and `percentage` (number)
    - `by_memory_gb` (array of objects): per-memory-size summary entries grouping built-in hardware anchors by system memory size (in GB), each containing `label` (string), `count` (integer), and `percentage` (number)

---

## 32. Fleet OS Distribution & Capture OS Breakdown

Added in `v0.1.0-alpha.49` to report operating system family distribution across all active profiles and to summarize built-in real-device captures by operating system family.

### `GET /api/v1/fleet/os-distribution`
Summarizes operating system family distribution across all active profiles, reporting profile totals, resolved versus unresolved OS family counts, distinct OS family count, the dominant OS family, and a grouped breakdown by OS family.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for OS distribution
    - `resolved_profiles` (integer): number of active profiles whose operating system family resolved from their assigned hardware anchor
    - `unresolved_profiles` (integer): number of active profiles whose operating system family could not be resolved
    - `unique_os_families` (integer): number of distinct operating system families represented across active profiles
    - `dominant_os` (string): operating system family with the highest active profile count (or `"none"` when no active profiles resolve to an OS family)
    - `by_os` (array of objects): per-OS-family summary entries grouping active profiles by operating system family, each containing `os_family` (string), `count` (integer), and `percentage` (number)

### `GET /api/v1/captures/os-breakdown`
Summarizes built-in real-device captures by operating system family, reporting total built-in captures, distinct OS family count, and a grouped breakdown for each OS family.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_builtin_captures` (integer): total number of built-in real-device captures available in the catalog
    - `unique_os_families` (integer): number of distinct operating system families represented across built-in real-device captures
    - `by_os` (array of objects): per-OS-family summary entries grouping built-in real-device captures by operating system family, each containing `os_family` (string), `count` (integer), and `percentage` (number)

---

## 33. Fleet Health Summary & Vault Key Status

Added in `v0.1.0-alpha.50` to summarize fleet-wide profile health distribution and letter grading across all active profiles and to report cryptographic vault key parameters, stored inventory counts, and zero-knowledge readiness.

### `GET /api/v1/fleet/health-summary`
Summarizes profile health across all active profiles, reporting profile totals, healthy, warning, and critical profile counts, the fleet average health score, the overall fleet letter grade, and a grouped breakdown by health status bucket.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for fleet health
    - `healthy_profiles` (integer): number of active profiles categorized in the healthy status bucket
    - `warning_profiles` (integer): number of active profiles categorized in the warning status bucket
    - `critical_profiles` (integer): number of active profiles categorized in the critical status bucket
    - `average_health_score` (number): mean per-profile health score across all active profiles (`0.0` to `100.0`)
    - `fleet_grade` (string): aggregate fleet letter grade (`"A"` through `"F"`) derived from `average_health_score`
    - `status_buckets` (array of objects): per-status summary entries grouping active profiles by health status, each containing `status` (string), `count` (integer), and `percentage` (number)

### `GET /api/v1/vault/key-status`
Reports cryptographic vault key configuration and readiness, including the active cipher suite, key derivation function, key/nonce/tag bit lengths, stored profile and snapshot counts, data directory readiness, and zero-knowledge enforcement status.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `cipher_suite` (string): authenticated encryption cipher suite used by the cryptographic vault (e.g., `"AES-256-GCM"`)
    - `kdf` (string): key derivation function used by the cryptographic vault (e.g., `"PBKDF2-HMAC-SHA256"`)
    - `key_bits` (integer): symmetric encryption key length in bits (e.g., `256`)
    - `nonce_bits` (integer): authenticated encryption nonce/IV length in bits (e.g., `96`)
    - `tag_bits` (integer): authentication tag length in bits (e.g., `128`)
    - `profile_count` (integer): total number of profiles currently stored in the daemon vault
    - `snapshot_count` (integer): total number of snapshots currently stored in the daemon vault
    - `data_dir_ready` (boolean): `true` when the cryptographic vault data directory exists and is ready for use
    - `zero_knowledge_enforced` (boolean): `true` when zero-knowledge client-side cryptographic isolation is enforced for vault operations

---

## 34. Fleet Policy Audit & Proxy Latency Summary

Added in `v0.1.0-alpha.51` to audit fleet-wide profile policy adherence across all active profiles and to summarize configured proxy relay readiness and protocol breakdown.

### `GET /api/v1/fleet/policy-audit`
Audits policy adherence across all active profiles, reporting profile totals, compliant versus non-compliant profile counts, overall policy adherence percentage, total findings, and per-profile policy audit details.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the policy audit
    - `compliant_profiles` (integer): number of active profiles passing all policy checks with zero findings
    - `non_compliant_profiles` (integer): number of active profiles with one or more policy findings
    - `compliance_pct` (number): percentage of active profiles passing all policy checks (`0.0` to `100.0`)
    - `total_findings` (integer): aggregate count of policy findings across all active profiles
    - `profiles` (array of objects): per-profile policy audit entries detailing each active profile's policy status and findings

### `GET /api/v1/proxies/latency-summary`
Summarizes configured local proxy relays across the daemon, reporting total configured relays, active versus inactive relay counts, HTTP versus SOCKS5 relay protocol counts, overall relay readiness ratio percentage, and per-relay latency and status entries.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_configured_relays` (integer): total number of proxy relays currently configured in the daemon
    - `active_relays` (integer): number of configured proxy relays that are currently active and ready
    - `inactive_relays` (integer): number of configured proxy relays that are currently inactive
    - `http_relays` (integer): number of configured proxy relays using the HTTP protocol
    - `socks5_relays` (integer): number of configured proxy relays using the SOCKS5 protocol
    - `ready_ratio_pct` (number): percentage of configured proxy relays currently active and ready (`0.0` to `100.0`)
    - `relays` (array of objects): per-relay summary entries detailing each configured proxy relay's protocol, readiness status, and latency details

---

## 35. Fleet Snapshot Coverage & Engine Patch Summary

Added in `v0.1.0-alpha.52` to report snapshot coverage across all active profiles and to summarize native Chromium and Gecko engine patch counts and series manifest presence.

### `GET /api/v1/fleet/snapshot-coverage`
Summarizes snapshot coverage across all active profiles, reporting profile totals, covered versus uncovered profile counts, total stored snapshots, average snapshots per profile, overall snapshot coverage percentage, and the list of uncovered profile IDs.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for snapshot coverage
    - `covered_profiles` (integer): number of active profiles with at least one stored snapshot
    - `uncovered_profiles` (integer): number of active profiles with zero stored snapshots
    - `total_snapshots` (integer): aggregate number of stored snapshots across all active profiles
    - `avg_snapshots_per_profile` (number): mean number of stored snapshots per active profile
    - `coverage_pct` (number): percentage of active profiles covered by at least one snapshot (`0.0` to `100.0`)
    - `uncovered_profile_ids` (array of strings): list of profile IDs for active profiles that currently have no stored snapshots

### `GET /api/v1/engines/patch-summary`
Summarizes native engine patch counts across the Chromium and Gecko patch trees, reporting per-engine and combined patch totals along with whether each engine's patch series manifest is present.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `chromium_patches` (integer): number of native patches present for the Chromium engine
    - `gecko_patches` (integer): number of native patches present for the Gecko engine
    - `total_patches` (integer): combined total number of native patches across Chromium and Gecko (`chromium_patches + gecko_patches`)
    - `chromium_series_present` (boolean): `true` when the Chromium patch series manifest is present
    - `gecko_series_present` (boolean): `true` when the Gecko patch series manifest is present

---

## 36. Fleet Audit Digest & Anchor Platform Matrix

Added in `v0.1.0-alpha.53` to summarize fleet-wide SHA-256 audit ledger integrity and activity metrics and to report a cross-tabulated matrix of built-in hardware anchors by operating system family and graphics backend.

### `GET /api/v1/fleet/audit-digest`
Summarizes the fleet SHA-256 audit ledger, reporting total recorded audit events, hash-chain verification status, the latest event hash, distinct action and referenced profile counts, and the average number of audit events per profile.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_events` (integer): total number of events recorded in the SHA-256 audit ledger
    - `chain_valid` (boolean): `true` when the SHA-256 audit hash chain verifies intact across all recorded entries
    - `latest_hash` (string): SHA-256 digest of the most recent audit ledger entry (or empty string when no audit events exist)
    - `unique_actions` (integer): number of distinct audit action types recorded across all audit events
    - `unique_profiles_referenced` (integer): number of distinct profiles referenced across all audit events
    - `events_per_profile_avg` (number): mean number of audit events per referenced profile

### `GET /api/v1/anchors/platform-matrix`
Cross-tabulates built-in hardware anchors by operating system family and graphics backend, reporting total anchors, distinct `(os_family, backend)` pair count, and per-cell counts and percentages.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_anchors` (integer): total number of built-in hardware anchors evaluated in the matrix
    - `unique_pairs` (integer): number of distinct `(os_family, backend)` combinations present across built-in hardware anchors
    - `cells` (array of objects): per-combination matrix entries grouping built-in hardware anchors by operating system family and graphics backend, each containing `os_family` (string), `backend` (string), `count` (integer), and `percentage` (number)

---

## 37. Font Pack Registry Status & Portable Key Readiness

Added in `v0.1.0-alpha.54` to report OS-scoped font pack registry availability and cross-OS isolation status, and to inspect portable cryptographic vault key configuration and cross-device sync readiness across all active profiles.

### `GET /api/v1/fonts/registry-status`
Reports the status of the OS-scoped font pack registry, including font root directory availability, supported operating system families, on-disk pack presence, total expected font count, cross-OS isolation enforcement, and per-pack registry entries.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `font_root_present` (boolean): `true` when the configured font pack root directory exists on disk
    - `os_families_supported` (integer): number of operating system font families supported by the font registry
    - `packs_present_on_disk` (integer): number of registered OS font packs currently present on disk
    - `total_expected_fonts` (integer): aggregate number of expected fonts across all registered OS font packs
    - `cross_os_isolation_enforced` (boolean): `true` when cross-OS font isolation is enforced across profile environments
    - `registered_packs` (array of objects): per-OS-family font pack registry entries detailing each registered font pack's metadata, expected font count, and on-disk readiness

### `GET /api/v1/vault/portable-key-status`
Reports portable vault key configuration and cross-device sync readiness across all active profiles, including the portable key schema version, key derivation scheme, cipher, machine-binding and cross-device compatibility flags, and profile portability metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `portable_key_version` (string): portable vault key format version identifier (e.g., `"prism-pk-v1"`)
    - `key_derivation` (string): key derivation scheme used for portable vault keys (e.g., `"HKDF-SHA256+PBKDF2"`)
    - `cipher` (string): authenticated encryption cipher used for portable vault storage (e.g., `"AES-256-GCM"`)
    - `machine_binding_disabled` (boolean): `true` when host-specific machine binding is disabled so encrypted vault payloads remain portable
    - `cross_device_sync_compatible` (boolean): `true` when the active vault key configuration is compatible with cross-device synchronization
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for portable key readiness
    - `portable_ready_profiles` (integer): number of active profiles with at least one stored snapshot ready for portable synchronization
    - `portable_readiness_pct` (number): percentage of active profiles ready for portable synchronization (`0.0` to `100.0`)

---

## 38. RFP Isolation Status & Relay Pool Diagnostics

Added in `v0.1.0-alpha.55` to report Resist Fingerprinting (RFP) isolation posture across all active profiles and to provide local proxy relay pool diagnostics, including loopback bind enforcement and DNS leak guard status.

### `GET /api/v1/privacy/rfp-isolation-status`
Reports Resist Fingerprinting (RFP) isolation posture across the daemon and active profiles, including first-party isolation, viewport letterboxing configuration, `requestAnimationFrame` timing coarsening, cross-OS font isolation, and profile isolation coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `first_party_isolation_enforced` (boolean): `true` when first-party isolation is enforced across profile storage and network partitions
    - `letterboxing_enabled` (boolean): `true` when viewport letterboxing is enabled to quantize exposed window dimensions
    - `letterbox_step_x` (integer): horizontal viewport letterboxing quantization step in pixels
    - `letterbox_step_y` (integer): vertical viewport letterboxing quantization step in pixels
    - `raf_timing_coarsened` (boolean): `true` when `requestAnimationFrame` timing precision is coarsened to mitigate timing side channels
    - `cross_os_font_isolation` (boolean): `true` when cross-OS font isolation is enforced across profile environments
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for RFP isolation status
    - `isolated_profiles` (integer): number of active profiles operating with full RFP isolation protections enabled
    - `isolation_coverage_pct` (number): percentage of active profiles covered by full RFP isolation protections (`0.0` to `100.0`)

### `GET /api/v1/relays/pool-diagnostics`
Reports local proxy relay pool diagnostics across all active profiles, including proxy-bound versus direct profile counts, active relay count, loopback-only bind enforcement, DNS leak guard status, and overall proxy coverage percentage.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the relay pool diagnostics
    - `proxy_bound_profiles` (integer): number of active profiles bound to a local proxy relay
    - `direct_profiles` (integer): number of active profiles configured for direct network connections without a proxy relay
    - `active_relays` (integer): number of configured local proxy relays that are currently active
    - `loopback_only_bind` (boolean): `true` when local proxy relays are restricted to loopback-only bind addresses (`127.0.0.1`)
    - `dns_leak_guard_enforced` (boolean): `true` when DNS leak guard protections are enforced for proxy-bound traffic
    - `proxy_coverage_pct` (number): percentage of active profiles bound to a local proxy relay (`0.0` to `100.0`)

---

## 39. Cookie Isolation Audit & Vault Rotation Plan

Added in `v0.1.0-alpha.56` to audit per-profile cookie database partitioning, first-party cookie jar enforcement, and portable cookie key wrapping across all active profiles, and to compute a zero-downtime cryptographic vault key rotation plan with batch sizing estimates.

### `GET /api/v1/privacy/cookie-isolation-audit`
Audits cookie isolation posture across the daemon and all active profiles, reporting per-profile cookie database partitioning, first-party cookie jar enforcement, portable cookie key wrapping, and profile isolation compliance metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `per_profile_db_partitioned` (boolean): `true` when cookie storage databases are partitioned per profile
    - `first_party_cookie_jar_enforced` (boolean): `true` when first-party cookie jar isolation is enforced across profile storage
    - `portable_cookie_key_wrapped` (boolean): `true` when profile cookie encryption keys are wrapped with the portable vault key
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the cookie isolation audit
    - `isolated_cookie_jars` (integer): number of active profiles operating with an isolated per-profile cookie jar
    - `isolation_compliance_pct` (number): percentage of active profiles meeting full cookie isolation compliance (`0.0` to `100.0`)

### `GET /api/v1/vault/rotation-plan`
Computes a cryptographic vault key rotation plan across all active profiles and stored snapshots, reporting the active cipher and key derivation function, zero-downtime rotation support, workload counts, and recommended batch sizing.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `active_cipher` (string): authenticated encryption cipher currently active for vault storage (e.g., `"AES-256-GCM"`)
    - `active_kdf` (string): key derivation function currently active for vault keys (e.g., `"HKDF-SHA256+PBKDF2"`)
    - `zero_downtime_supported` (boolean): `true` when the active vault configuration supports zero-downtime key rotation
    - `total_profiles` (integer): total number of active (non-deleted) profiles included in the vault rotation plan
    - `total_snapshots` (integer): aggregate number of stored snapshots across all active profiles covered by the rotation plan
    - `recommended_batch_size` (integer): recommended number of vault entries to process per batch during key rotation
    - `estimated_batches` (integer): estimated total number of batches required to complete key rotation across all covered entries

---

## 40. DNS Partition Audit & Shader Coherence Status

Added in `v0.1.0-alpha.57` to audit per-profile DNS cache isolation, proxy-tunneled DNS enforcement, and host OS DNS fallback suppression across all active profiles, and to report graphics shader, canvas warmup, and WebAudio FFT coherence posture across built-in hardware anchors and active profiles.

### `GET /api/v1/privacy/dns-partition-audit`
Audits DNS partitioning posture across the daemon and all active profiles, reporting per-profile DNS cache isolation, proxy-tunneled DNS enforcement, host OS DNS fallback suppression, active relay counts, and profile DNS isolation coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `per_profile_dns_cache_isolated` (boolean): `true` when DNS resolver caches are isolated per profile
    - `proxy_tunnel_dns_enforced` (boolean): `true` when DNS resolution is enforced through the configured proxy tunnel for proxy-bound profiles
    - `host_os_dns_fallback_disabled` (boolean): `true` when fallback to the host operating system DNS resolver is disabled
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the DNS partition audit
    - `proxy_tunneled_profiles` (integer): number of active profiles routing DNS resolution through a proxy tunnel
    - `active_relays` (integer): number of configured local proxy relays that are currently active
    - `dns_isolation_coverage_pct` (number): percentage of active profiles covered by isolated DNS partitioning (`0.0` to `100.0`)

### `GET /api/v1/engine/shader-coherence-status`
Reports shader, canvas warmup, and WebAudio FFT coherence status across the engine and all active profiles, including WebGL2 precision anchoring, deterministic canvas warmup, WebAudio FFT floor enforcement, hardware anchor counts by graphics backend, and active profile totals.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `webgl2_precision_anchored` (boolean): `true` when WebGL2 shader precision formats are anchored to hardware capture profiles
    - `canvas_warmup_deterministic` (boolean): `true` when deterministic canvas warmup is enabled across profile environments
    - `webaudio_fft_floor_enforced` (boolean): `true` when WebAudio FFT floor enforcement is active across profile environments
    - `total_anchors` (integer): total number of built-in hardware anchors evaluated for shader coherence
    - `d3d11_anchors` (integer): number of built-in hardware anchors using the Direct3D 11 (`D3D11`) graphics backend
    - `metal_anchors` (integer): number of built-in hardware anchors using the Metal graphics backend
    - `vulkan_anchors` (integer): number of built-in hardware anchors using the Vulkan graphics backend
    - `opengl_anchors` (integer): number of built-in hardware anchors using the OpenGL graphics backend
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for shader coherence status

---

## 41. Storage Partition Audit & TLS Partition Status

Added in `v0.1.0-alpha.58` to audit per-profile storage partitioning, first-party isolation (FPI) storage key enforcement, cross-context channel/worker/lock isolation, and quota GiB bucketing across all active profiles, and to report TLS session ticket, OCSP cache, client certificate cache, and QUIC connection coalescing partition isolation across active profiles and relays.

### `GET /api/v1/privacy/storage-partition-audit`
Audits storage partitioning posture across the daemon and all active profiles, reporting first-party isolation (FPI) storage key enforcement, `BroadcastChannel`, `SharedWorker`, and Web Locks isolation, storage quota GiB bucketing, and profile partition coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `fpi_storage_key_enforced` (boolean): `true` when first-party isolation (FPI) storage keys are enforced across profile storage partitions
    - `broadcast_channel_isolated` (boolean): `true` when `BroadcastChannel` messaging is isolated per storage partition
    - `shared_worker_isolated` (boolean): `true` when `SharedWorker` instances are isolated per storage partition
    - `web_locks_isolated` (boolean): `true` when Web Locks API lock scopes are isolated per storage partition
    - `quota_gib_bucketing_enabled` (boolean): `true` when storage quota estimates are bucketed to GiB granularity to mitigate storage-size side channels
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the storage partition audit
    - `partitioned_profiles` (integer): number of active profiles operating with full storage partitioning enabled
    - `partition_coverage_pct` (number): percentage of active profiles covered by full storage partitioning (`0.0` to `100.0`)

### `GET /api/v1/privacy/tls-partition-status`
Reports TLS and transport-layer partition isolation posture across the daemon, active profiles, and local proxy relays, including FPI-scoped TLS session ticket isolation, OCSP response cache isolation, client certificate cache isolation, QUIC connection coalescing isolation, and overall TLS isolation coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `session_ticket_fpi_isolated` (boolean): `true` when TLS session tickets and session caches are isolated by first-party isolation (FPI) partition key
    - `ocsp_cache_isolated` (boolean): `true` when OCSP response caches are isolated per profile and partition
    - `client_cert_cache_isolated` (boolean): `true` when TLS client certificate selection caches are isolated per profile and partition
    - `quic_coalescing_isolated` (boolean): `true` when QUIC connection coalescing is restricted to matching isolation partitions
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for TLS partition status
    - `active_relays` (integer): number of configured local proxy relays that are currently active
    - `tls_isolation_coverage_pct` (number): percentage of active profiles covered by TLS partition isolation (`0.0` to `100.0`)

---

## 42. Network Header Coherence & Media Surface Isolation

Added in `v0.1.0-alpha.59` to report network header coherence posture across all active profiles, including RFP-normalized `Accept-Language` headers, strict `Referer` trimming, OS-coherent Client Hints, and FPI-isolated WebSocket/SSE connections, and to report media and peripheral surface isolation across audio output `sinkId` partitioning, Battery/Vibration API suppression, Wake Lock and EyeDropper guarding, and anchored WebRTC RTP codec ordering.

### `GET /api/v1/privacy/network-header-coherence`
Reports network header and transport coherence posture across the daemon and all active profiles, including RFP-normalized `Accept-Language` headers, strict `Referer` header trimming, OS-coherent Client Hints (`Sec-CH-UA-*`), first-party isolation (FPI) for WebSocket and Server-Sent Events (SSE) streams, and profile coherence coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `accept_language_rfp_normalized` (boolean): `true` when `Accept-Language` request headers are normalized under resist-fingerprinting (RFP) rules
    - `referer_strict_trimmed` (boolean): `true` when cross-origin `Referer` headers are strictly trimmed to minimize origin and path leakage
    - `client_hints_os_coherent` (boolean): `true` when User-Agent Client Hints (`Sec-CH-UA-*`) remain coherent with each profile's anchored OS and platform identity
    - `websocket_sse_fpi_isolated` (boolean): `true` when WebSocket and Server-Sent Events (SSE) connections are isolated by first-party isolation (FPI) partition key
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for network header coherence
    - `coherent_profiles` (integer): number of active profiles operating with full network header coherence enabled
    - `coherence_coverage_pct` (number): percentage of active profiles covered by full network header coherence (`0.0` to `100.0`)

### `GET /api/v1/privacy/media-surface-isolation`
Reports media and hardware surface isolation posture across the daemon and all active profiles, including per-partition audio output `sinkId` isolation, Battery Status and Vibration API suppression, Screen Wake Lock and EyeDropper API guarding, anchored WebRTC RTP codec ordering, and profile isolation coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `audio_sinkid_isolated` (boolean): `true` when audio output device `sinkId` identifiers are isolated per profile and storage partition
    - `battery_vibration_suppressed` (boolean): `true` when Battery Status and Vibration APIs are suppressed to prevent hardware state and device-class probing
    - `wake_lock_eyedropper_guarded` (boolean): `true` when Screen Wake Lock and EyeDropper APIs are guarded against unauthorized surface access
    - `webrtc_rtp_order_anchored` (boolean): `true` when WebRTC RTP codec and header-extension ordering is anchored to a deterministic profile template
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for media surface isolation
    - `isolated_profiles` (integer): number of active profiles operating with full media surface isolation enabled
    - `isolation_coverage_pct` (number): percentage of active profiles covered by full media surface isolation (`0.0` to `100.0`)

---

## 43. Canvas/WebGPU Coherence & Vault Zero-Knowledge Audit

Added in `v0.1.0-alpha.60` to report 2D canvas and WebGPU rendering coherence posture across all active profiles—including anchored color spaces, deterministic PNG filtering, coarsened WebGPU timestamp queries, and anchored preferred canvas formats—and to audit zero-knowledge vault posture across active profiles and stored snapshots, verifying authenticated encryption, key derivation, zero plaintext at rest, local-only key custody, and AEAD tag verification.

### `GET /api/v1/engine/canvas-webgpu-coherence`
Reports 2D canvas and WebGPU coherence posture across the engine and all active profiles, including color space anchoring, deterministic PNG filter enforcement, WebGPU timestamp coarsening and bucket granularity, anchored preferred canvas format reporting, and profile coherence coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `color_space_anchored` (boolean): `true` when 2D canvas and WebGPU color spaces are anchored to each profile's hardware capture configuration
    - `png_filter_deterministic` (boolean): `true` when canvas PNG export filtering is deterministic across profile environments
    - `webgpu_timestamp_coarsened` (boolean): `true` when WebGPU timestamp queries are coarsened to mitigate high-resolution timing side channels
    - `webgpu_timestamp_bucket_us` (integer): coarsening bucket granularity in microseconds applied to WebGPU timestamp queries
    - `preferred_canvas_format_anchored` (boolean): `true` when the preferred WebGPU canvas format is anchored to each profile's target graphics backend
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for canvas and WebGPU coherence
    - `coherent_profiles` (integer): number of active profiles operating with full canvas and WebGPU coherence enabled
    - `coherence_coverage_pct` (number): percentage of active profiles covered by full canvas and WebGPU coherence (`0.0` to `100.0`)

### `GET /api/v1/vault/zero-knowledge-audit`
Audits zero-knowledge cryptographic vault posture across all active profiles and stored snapshots, reporting the active authenticated cipher and key derivation function, zero plaintext at rest enforcement, local-only key custody, AEAD tag verification, audited workload counts, and overall compliance score.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `cipher` (string): authenticated encryption cipher active for vault storage (e.g., `"AES-256-GCM"`)
    - `kdf` (string): key derivation function active for vault keys (e.g., `"HKDF-SHA256+PBKDF2"`)
    - `zero_plaintext_at_rest` (boolean): `true` when vault storage enforces zero plaintext persistence at rest
    - `local_key_custody_only` (boolean): `true` when vault encryption keys remain strictly under local device custody without remote escrow
    - `aead_tag_verified` (boolean): `true` when AEAD authentication tags are verified across audited vault entries
    - `audited_profiles` (integer): total number of active (non-deleted) profiles audited in the zero-knowledge vault check
    - `audited_snapshots` (integer): aggregate number of stored snapshots across active profiles audited in the zero-knowledge vault check
    - `compliance_score_pct` (number): percentage score reflecting zero-knowledge vault compliance across audited checks and entries (`0.0` to `100.0`)

---

## 44. WebRTC Leak Audit & Locale/Sensor Coherence

Added in `v0.1.0-alpha.61` to audit WebRTC IP leak protection across active profiles and local proxy relays—including private LAN IP candidate blocking, mDNS `.local` host stripping, and ephemeral ICE `ufrag` enforcement—and to report locale, timezone, and peripheral sensor coherence across active profiles, including BCP 47/timezone alignment, desktop touch-point clamping, desktop motion sensor blocking, and media device label masking.

### `GET /api/v1/privacy/webrtc-leak-audit`
Audits WebRTC IP leak protection posture across the daemon, active profiles, and local proxy relays, reporting private LAN IP candidate blocking, mDNS `.local` host stripping, ephemeral ICE `ufrag` enforcement, proxy-protected profile counts, active relay counts, and overall leak protection coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `private_lan_ip_blocked` (boolean): `true` when private LAN IPv4/IPv6 host candidates are blocked from WebRTC ICE candidate gathering
    - `mdns_local_host_stripped` (boolean): `true` when mDNS `.local` host candidates are stripped from WebRTC SDP and ICE negotiation
    - `ephemeral_ice_ufrag_enforced` (boolean): `true` when per-session ephemeral ICE `ufrag` credentials are enforced across WebRTC peer connections
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the WebRTC leak audit
    - `proxy_protected_profiles` (integer): number of active profiles operating with proxy-routed WebRTC leak protection enabled
    - `active_relays` (integer): number of configured local proxy relays that are currently active
    - `leak_protection_pct` (number): percentage of active profiles covered by WebRTC leak protection (`0.0` to `100.0`)

### `GET /api/v1/privacy/locale-sensor-coherence`
Reports locale, timezone, and peripheral sensor coherence posture across the daemon and all active profiles, including BCP 47 locale and timezone alignment, desktop `maxTouchPoints` clamping, desktop motion sensor blocking, media device label masking, and profile coherence coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `bcp47_timezone_coherent` (boolean): `true` when each profile's BCP 47 locale tags remain coherent with its configured timezone
    - `desktop_touch_points_clamped` (boolean): `true` when desktop profile touch-point counts (`navigator.maxTouchPoints`) are clamped to desktop-coherent values
    - `desktop_motion_sensors_blocked` (boolean): `true` when desktop motion and orientation sensor APIs are blocked across desktop profiles
    - `media_device_labels_masked` (boolean): `true` when enumerated media input/output device labels are masked prior to explicit permission grants
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for locale and sensor coherence
    - `coherent_profiles` (integer): number of active profiles operating with full locale and sensor coherence enabled
    - `coherence_coverage_pct` (number): percentage of active profiles covered by full locale and sensor coherence (`0.0` to `100.0`)

---

## 45. WebCodecs Peripheral Guard & FPI Network Summary

Added in `v0.1.0-alpha.62` to report WebCodecs concurrency clamping and peripheral hardware API guarding across active profiles—including concurrent decoder limits, default blocking of peripheral APIs, and Bluetooth discovery suppression—and to summarize first-party isolation (FPI) network posture across active profiles and local proxy relays, including DNS prefetch isolation, HTTP/3 GREASE coherence, partitioned CSP reporting, ad topics suppression, and strict storage access enforcement.

### `GET /api/v1/privacy/webcodecs-peripheral-guard`
Reports WebCodecs concurrency clamping and peripheral API guard posture across the daemon and all active profiles, including concurrent decoder limits, default peripheral API blocking, Bluetooth discovery suppression, guarded profile counts, and overall guard coverage metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `webcodecs_concurrency_clamped` (boolean): `true` when WebCodecs concurrent hardware/software decoder capacity is clamped to prevent media-pipeline capability probing
    - `max_concurrent_decoders` (integer): maximum number of concurrent WebCodecs decoders permitted per profile session
    - `peripheral_apis_blocked_by_default` (boolean): `true` when peripheral hardware APIs (such as WebUSB, WebHID, and WebSerial) are blocked by default without explicit user consent
    - `bluetooth_discovery_suppressed` (boolean): `true` when Web Bluetooth device discovery and adapter enumeration are suppressed across active profiles
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebCodecs and peripheral guard posture
    - `guarded_profiles` (integer): number of active profiles operating with full WebCodecs and peripheral API guarding enabled
    - `guard_coverage_pct` (number): percentage of active profiles covered by full WebCodecs and peripheral API guarding (`0.0` to `100.0`)

### `GET /api/v1/privacy/fpi-network-summary`
Reports first-party isolation (FPI) network posture across the daemon, active profiles, and local proxy relays, including DNS prefetch isolation, HTTP/3 GREASE coherence, partitioned Content Security Policy (CSP) reporting, ad topics suppression, strict storage access enforcement, active relay counts, and overall FPI compliance metrics.

- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `dns_prefetch_isolated` (boolean): `true` when speculative DNS prefetch requests are isolated per first-party isolation (FPI) partition key
    - `http3_grease_coherent` (boolean): `true` when HTTP/3 and QUIC GREASE parameters remain coherent with each profile's anchored transport identity
    - `csp_reporting_partitioned` (boolean): `true` when Content Security Policy (CSP) violation reports are partitioned by first-party isolation (FPI) context
    - `ad_topics_suppressed` (boolean): `true` when browser-level advertising topics and interest-cohort classification APIs are suppressed
    - `storage_access_strict` (boolean): `true` when cross-site Storage Access API grants enforce strict first-party isolation rules
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the FPI network summary
    - `active_relays` (integer): number of configured local proxy relays that are currently active
    - `fpi_compliance_pct` (number): percentage of active profiles meeting full FPI network isolation compliance (`0.0` to `100.0`)

---

## 46. Timing Precision Audit & Relay Circuit Isolation

Added in `v0.1.0-alpha.63` to audit per-profile timing precision coarsening, `SharedArrayBuffer` isolation, and deterministic timer jitter across active profiles, and to report per-profile relay circuit and stream isolation coverage distinguishing relay-backed versus direct profiles while enforcing upstream credential redaction. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/timing-precision-audit`
Returns per-profile timing precision coarsening, `SharedArrayBuffer` isolation, and deterministic timer jitter audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `timer_coarsening_enabled` (boolean): `true` when high-resolution timer coarsening is enabled across active profiles
    - `performance_now_resolution_us` (integer): coarsened `performance.now()` timer resolution in microseconds (`100`)
    - `shared_array_buffer_isolated` (boolean): `true` when `SharedArrayBuffer` is isolated per profile and cross-origin isolation boundary
    - `deterministic_jitter_per_profile` (boolean): `true` when deterministic per-profile timer jitter is enabled
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated in the timing precision audit
    - `audited_profiles` (integer): number of active profiles audited with full timing precision protections enabled
    - `coverage_pct` (number): percentage of active profiles covered by timing precision audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/relays/circuit-isolation`
Returns per-profile relay circuit and stream isolation coverage across the daemon and all active profiles, distinguishing relay-backed versus direct profiles while enforcing upstream credential redaction.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `per_profile_circuit_isolation` (boolean): `true` when relay circuits and streams are isolated per profile
    - `credential_redaction_enforced` (boolean): `true` when upstream proxy credentials are redacted from all diagnostics, logs, and API payloads
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for relay circuit isolation
    - `relay_backed_profiles` (integer): number of active profiles routed through an isolated local loopback proxy relay
    - `direct_profiles` (integer): number of active profiles operating without a proxy relay (direct connection)
    - `isolated_circuits` (integer): count of active isolated per-profile relay circuits currently maintained by `prismd`
    - `isolation_coverage_pct` (number): percentage of active profiles covered by per-profile relay circuit isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 47. CHIPS Bounce-Tracking Isolation & Vault KDF Integrity

Added in `v0.1.0-alpha.64` to report per-profile CHIPS partitioned cookie enforcement, bounce-tracking state purge, and storage bucket isolation metrics across active profiles, and to audit zero-knowledge vault AES-256-GCM enforcement, portable per-profile key isolation, minimum KDF iteration floor (`200000`), and encryption coverage metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/chips-bounce-isolation`
Returns per-profile CHIPS partitioned cookie enforcement, bounce-tracking state purge, and storage bucket isolation metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `chips_partitioned_cookies_enforced` (boolean): `true` when Cookies Having Independent Partitioned State (CHIPS) partitioned cookies are enforced per profile
    - `bounce_tracking_purge_enabled` (boolean): `true` when automated bounce-tracking state purge is enabled across active profiles
    - `storage_buckets_isolated` (boolean): `true` when per-profile storage buckets are isolated across partition boundaries
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for CHIPS and bounce-tracking isolation
    - `protected_profiles` (integer): number of active profiles operating with full CHIPS partitioned cookie, bounce-tracking purge, and storage bucket isolation enabled
    - `protection_coverage_pct` (number): percentage of active profiles covered by CHIPS and bounce-tracking isolation protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/vault/kdf-integrity`
Returns zero-knowledge vault AES-256-GCM enforcement, portable per-profile key isolation, minimum KDF iteration floor (`200000`), and encryption coverage metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `aes_256_gcm_enforced` (boolean): `true` when AES-256-GCM authenticated encryption is enforced for zero-knowledge vault storage
    - `portable_profile_key_isolated` (boolean): `true` when portable per-profile encryption keys are strictly isolated from other profiles
    - `zero_plaintext_leakage` (boolean): `true` when zero-knowledge vault storage enforces zero plaintext leakage at rest and across diagnostics
    - `kdf_min_iterations` (integer): minimum key derivation function (KDF) iteration floor enforced for vault key derivation (`200000`)
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for vault KDF integrity
    - `encrypted_profiles` (integer): number of active profiles with verified encrypted zero-knowledge vault storage
    - `integrity_coverage_pct` (number): percentage of active profiles covered by verified vault KDF and encryption integrity (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 48. Font & Subframe Coherence & Network ECH/ALPS Status

Added in `v0.1.0-alpha.65` to report per-profile OS-bundled font visibility caps (`64`), subframe commit coarsening, and `OffscreenCanvas` worker farble seed coherence metrics across active profiles, and to audit per-profile Encrypted Client Hello (ECH) config partitioning, TLS ALPS coherence, HTTP 103 Early Hints isolation, and Network Error Logging (NEL) suppression metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/font-subframe-coherence`
Returns per-profile OS-bundled font visibility cap (`64`), subframe commit coarsening, and `OffscreenCanvas` worker farble seed coherence metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `os_bundled_fonts_enforced` (boolean): `true` when exposed font enumeration is restricted to OS-bundled fonts per profile
    - `max_exposed_fonts` (integer): maximum number of OS-bundled fonts exposed per profile (`64`)
    - `subframe_commit_coarsened` (boolean): `true` when cross-origin subframe commit timing is coarsened per profile
    - `offscreen_canvas_seeded` (boolean): `true` when `OffscreenCanvas` worker farble seeds are coherently bound to each profile's session seed
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for font and subframe coherence
    - `coherent_profiles` (integer): number of active profiles operating with full OS-bundled font cap, subframe commit coarsening, and `OffscreenCanvas` worker seed coherence enabled
    - `coherence_pct` (number): percentage of active profiles covered by full font and subframe coherence (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/network-ech-alps-status`
Returns per-profile Encrypted Client Hello (ECH) config partitioning, TLS ALPS coherence, HTTP 103 Early Hints isolation, and Network Error Logging (NEL) suppression metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `ech_config_partitioned` (boolean): `true` when Encrypted Client Hello (ECH) configurations are partitioned per profile
    - `tls_alps_coherent` (boolean): `true` when TLS Application-Layer Protocol Settings (ALPS) negotiation remains coherent with each profile's anchored transport identity
    - `early_hints_103_isolated` (boolean): `true` when HTTP `103 Early Hints` speculative preload and preconnect responses are isolated per profile partition
    - `nel_reporting_suppressed` (boolean): `true` when Network Error Logging (NEL) background telemetry reporting is suppressed across active profiles
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for ECH, ALPS, Early Hints, and NEL isolation
    - `isolated_profiles` (integer): number of active profiles operating with full ECH partitioning, TLS ALPS coherence, HTTP 103 Early Hints isolation, and NEL suppression enabled
    - `isolation_pct` (number): percentage of active profiles covered by full network ECH/ALPS and Early Hints isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 49. Audio/WebAuthn Guard & CookieStore/Sync Isolation

Added in `v0.1.0-alpha.66` to report per-profile WebAudio `BiquadFilter`/`DynamicsCompressor` determinism, WebAuthn PRF isolation, and `MediaSession` position-state coarsening metrics across active profiles, and to audit per-profile CookieStore API first-party isolation (FPI) enforcement, Background Fetch/Sync isolation, `PushManager` subscription partitioning, and DNS-over-HTTPS (DoH) bootstrap isolation metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/audio-webauthn-guard`
Returns per-profile WebAudio `BiquadFilter`/`DynamicsCompressor` determinism, WebAuthn PRF isolation, and `MediaSession` position-state coarsening metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `biquad_coeff_deterministic` (boolean): `true` when WebAudio `BiquadFilter` coefficient calculations are deterministic per profile
    - `compressor_reduction_clamped` (boolean): `true` when WebAudio `DynamicsCompressor` reduction values are deterministically clamped per profile
    - `webauthn_prf_isolated` (boolean): `true` when WebAuthn Pseudo-Random Function (PRF) extension evaluations are isolated per profile
    - `media_session_coarsened` (boolean): `true` when `MediaSession` position-state timestamps and playback durations are coarsened per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for audio, WebAuthn, and `MediaSession` guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full WebAudio determinism, WebAuthn PRF isolation, and `MediaSession` position-state coarsening enabled
    - `guard_coverage_pct` (number): percentage of active profiles covered by audio, WebAuthn, and `MediaSession` guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/cookiestore-sync-isolation`
Returns per-profile CookieStore API first-party isolation (FPI) enforcement, Background Fetch/Sync isolation, `PushManager` subscription partitioning, and DoH bootstrap isolation metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `cookie_store_fpi_enforced` (boolean): `true` when the CookieStore API enforces first-party isolation (FPI) across active profiles
    - `background_sync_isolated` (boolean): `true` when Background Fetch and Background Sync registrations are isolated per profile partition
    - `push_subscription_partitioned` (boolean): `true` when `PushManager` subscriptions and endpoints are partitioned per profile
    - `doh_bootstrap_isolated` (boolean): `true` when DNS-over-HTTPS (DoH) bootstrap resolution state is isolated per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for CookieStore, Background Sync, `PushManager`, and DoH bootstrap isolation
    - `isolated_profiles` (integer): number of active profiles operating with full CookieStore FPI enforcement, Background Fetch/Sync isolation, `PushManager` subscription partitioning, and DoH bootstrap isolation enabled
    - `isolation_coverage_pct` (number): percentage of active profiles covered by CookieStore, Background Sync, `PushManager`, and DoH bootstrap isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 50. WebGPU Pipeline Isolation & Letterbox/SCTP Audit

Added in `v0.1.0-alpha.67` to report per-profile WebGPU pipeline cache partitioning, deterministic WGSL `f32` execution, and shader warmup isolation metrics across active profiles, and to audit per-profile `200x100` viewport letterboxing enforcement, CSS container-query clamping, Window Controls Overlay (WCO) geometry clamping, and SCTP DataChannel guard metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgpu-pipeline-isolation`
Returns per-profile WebGPU pipeline cache partitioning, deterministic WGSL `f32` execution, and shader warmup isolation metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `pipeline_cache_partitioned` (boolean): `true` when WebGPU compiled pipeline caches are partitioned per profile
    - `wgsl_f32_deterministic` (boolean): `true` when WGSL `f32` floating-point shader math enforces deterministic evaluation per profile
    - `shader_warmup_isolated` (boolean): `true` when WebGPU shader compilation and warmup state is isolated per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU pipeline isolation
    - `isolated_profiles` (integer): number of active profiles operating with full WebGPU pipeline cache partitioning, deterministic WGSL `f32` execution, and shader warmup isolation enabled
    - `isolation_pct` (number): percentage of active profiles covered by full WebGPU pipeline isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/letterbox-sctp-audit`
Returns per-profile `200x100` viewport letterboxing enforcement, CSS container-query clamping, Window Controls Overlay (WCO) geometry clamping, and SCTP DataChannel guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `letterbox_200x100_enforced` (boolean): `true` when viewport dimensions are rounded to `200x100` pixel letterbox increments per profile
    - `container_query_clamped` (boolean): `true` when CSS container-query viewport and container dimension queries are clamped to letterboxed bounds per profile
    - `wco_geometry_clamped` (boolean): `true` when Window Controls Overlay (WCO) titlebar area geometry is clamped per profile
    - `sctp_datachannel_guarded` (boolean): `true` when SCTP DataChannel transport negotiation and metadata exposure are guarded per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for letterboxing, geometry clamping, and SCTP DataChannel protections
    - `compliant_profiles` (integer): number of active profiles operating with full `200x100` letterboxing, container-query clamping, WCO geometry clamping, and SCTP DataChannel guard protections enabled
    - `compliance_pct` (number): percentage of active profiles covered by full letterboxing, geometry clamping, and SCTP DataChannel protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 51. QPACK/TLS Ticket Partitioning & BFCache/IME Guard

Added in `v0.1.0-alpha.68` to report per-profile HTTP/3 QPACK dynamic table partitioning, TLS session ticket first-party isolation (FPI), and WebTransport MTU clamping metrics across active profiles, and to audit per-profile Back/Forward Cache (BFCache) cross-site eviction, speculative prerender FPI guarding, Input Method Editor (IME) bounds letterboxing, and `VirtualKeyboard` geometry clamping metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/qpack-ticket-partition`
Returns per-profile HTTP/3 QPACK dynamic table partitioning, TLS session ticket first-party isolation (FPI), and WebTransport MTU clamping metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `qpack_table_partitioned` (boolean): `true` when HTTP/3 QPACK dynamic header-compression tables are partitioned per profile
    - `tls_ticket_fpi_isolated` (boolean): `true` when TLS session resumption tickets enforce first-party isolation (FPI) per profile
    - `webtransport_mtu_clamped` (boolean): `true` when WebTransport datagram maximum transmission unit (MTU) values are clamped per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QPACK, TLS ticket, and WebTransport MTU isolation
    - `isolated_profiles` (integer): number of active profiles operating with full QPACK dynamic table partitioning, TLS ticket FPI isolation, and WebTransport MTU clamping enabled
    - `isolation_pct` (number): percentage of active profiles covered by full QPACK, TLS ticket, and WebTransport MTU isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/bfcache-ime-guard`
Returns per-profile Back/Forward Cache (BFCache) cross-site eviction, speculative prerender first-party isolation (FPI) guarding, Input Method Editor (IME) bounds letterboxing, and `VirtualKeyboard` geometry clamping metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `bfcache_cross_site_evicted` (boolean): `true` when cross-site navigation entries are evicted from the Back/Forward Cache (BFCache) per profile
    - `prerender_fpi_guarded` (boolean): `true` when speculative prerender activations enforce first-party isolation (FPI) boundaries per profile
    - `ime_bounds_letterboxed` (boolean): `true` when Input Method Editor (IME) composition bounding rectangles are clamped to letterboxed viewport increments per profile
    - `virtual_keyboard_clamped` (boolean): `true` when `VirtualKeyboard` API bounding geometry is clamped per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for BFCache, prerender, IME, and `VirtualKeyboard` guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full BFCache cross-site eviction, prerender FPI guarding, IME bounds letterboxing, and `VirtualKeyboard` geometry clamping enabled
    - `guard_pct` (number): percentage of active profiles covered by full BFCache, prerender, IME, and `VirtualKeyboard` guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 52. SVCB/GREASE Guard & Broadcast/Clipboard Guard

Added in `v0.1.0-alpha.69` to report per-profile DNS SVCB/HTTPS ECH retry partitioning, HTTP/3 GREASE deterministic seeding, and Periodic Background Sync gating metrics across active profiles, and to audit per-profile `BroadcastChannel` first-party isolation (FPI), Async Clipboard custom-format guarding, Canvas color-space anchoring, and Fullscreen viewport letterbox clamping metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/svcb-grease-guard`
Returns per-profile DNS SVCB/HTTPS Encrypted Client Hello (ECH) retry partitioning, HTTP/3 GREASE deterministic seeding, and Periodic Background Sync gating metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `svcb_ech_retry_partitioned` (boolean): `true` when DNS SVCB/HTTPS Encrypted Client Hello (ECH) retry configurations are partitioned per profile
    - `http3_grease_seeded` (boolean): `true` when HTTP/3 GREASE frame, setting, and transport-parameter values are deterministically seeded per profile
    - `periodic_bg_sync_gated` (boolean): `true` when Periodic Background Sync registrations and wake-up intervals are gated per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for SVCB/ECH retry partitioning, HTTP/3 GREASE seeding, and Periodic Background Sync gating
    - `protected_profiles` (integer): number of active profiles operating with full SVCB/ECH retry partitioning, HTTP/3 GREASE seeding, and Periodic Background Sync gating enabled
    - `protection_pct` (number): percentage of active profiles covered by full SVCB/ECH retry, HTTP/3 GREASE, and Periodic Background Sync protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/broadcast-clipboard-guard`
Returns per-profile `BroadcastChannel` first-party isolation (FPI), Async Clipboard custom-format guarding, Canvas color-space anchoring, and Fullscreen viewport letterbox clamping metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `broadcast_channel_fpi_isolated` (boolean): `true` when `BroadcastChannel` cross-tab messaging enforces first-party isolation (FPI) boundaries per profile
    - `clipboard_custom_format_guarded` (boolean): `true` when Async Clipboard API custom web format reads and writes are guarded per profile
    - `canvas_colorspace_anchored` (boolean): `true` when HTML Canvas 2D and WebGL color-space reporting and pixel conversion are anchored to a consistent profile-level color space
    - `fullscreen_letterbox_clamped` (boolean): `true` when Fullscreen API viewport dimensions are clamped to letterboxed bounds per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for `BroadcastChannel`, clipboard custom-format, Canvas color-space, and Fullscreen letterbox isolation
    - `isolated_profiles` (integer): number of active profiles operating with full `BroadcastChannel` FPI isolation, clipboard custom-format guarding, Canvas color-space anchoring, and Fullscreen letterbox clamping enabled
    - `isolation_pct` (number): percentage of active profiles covered by full `BroadcastChannel`, clipboard custom-format, Canvas color-space, and Fullscreen letterbox isolation (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 53. HTTP/2 ALPN Coherence & Pointer/Viewport Guard

Added in `v0.1.0-alpha.70` to report per-profile HTTP/2 initial window-size anchoring, TLS ALPN protocol-order validation, and Service Worker navigation-preload first-party isolation (FPI) gating metrics across active profiles, and to audit per-profile Pointer Lock movement coarsening, `VisualViewport` letterbox clamping, HDR dynamic-range media-query anchoring, and IndexedDB first-party isolation (FPI) storage bucketing metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/http2-alpn-coherence`
Returns per-profile HTTP/2 initial window-size anchoring, TLS ALPN protocol-order validation, and Service Worker navigation-preload first-party isolation (FPI) gating metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `http2_window_anchored` (boolean): `true` when HTTP/2 connection and stream initial window sizes are anchored to a consistent profile-level transport baseline
    - `tls_alpn_order_valid` (boolean): `true` when TLS Application-Layer Protocol Negotiation (ALPN) protocol ordering matches each profile's anchored transport configuration
    - `sw_nav_preload_fpi_gated` (boolean): `true` when Service Worker navigation-preload requests enforce first-party isolation (FPI) gating per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for HTTP/2 window anchoring, TLS ALPN order validation, and Service Worker navigation-preload FPI gating
    - `coherent_profiles` (integer): number of active profiles operating with full HTTP/2 window anchoring, valid TLS ALPN protocol ordering, and Service Worker navigation-preload FPI gating enabled
    - `coherence_pct` (number): percentage of active profiles covered by full HTTP/2, TLS ALPN, and Service Worker navigation-preload coherence (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/pointer-viewport-guard`
Returns per-profile Pointer Lock movement coarsening, `VisualViewport` letterbox clamping, HDR dynamic-range anchoring, and IndexedDB first-party isolation (FPI) storage bucketing metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `pointer_lock_coarsened` (boolean): `true` when Pointer Lock API `movementX`/`movementY` deltas are coarsened per profile
    - `visual_viewport_letterboxed` (boolean): `true` when `VisualViewport` dimensions and offsets are clamped to letterboxed bounds per profile
    - `hdr_dynamic_range_anchored` (boolean): `true` when CSS `dynamic-range` and HDR display-capability queries are anchored to a consistent profile-level baseline
    - `indexeddb_fpi_bucketed` (boolean): `true` when IndexedDB storage buckets enforce first-party isolation (FPI) boundaries per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Pointer Lock coarsening, `VisualViewport` letterboxing, HDR dynamic-range anchoring, and IndexedDB FPI bucketing
    - `guarded_profiles` (integer): number of active profiles operating with full Pointer Lock coarsening, `VisualViewport` letterboxing, HDR dynamic-range anchoring, and IndexedDB FPI bucketing enabled
    - `guard_pct` (number): percentage of active profiles covered by full Pointer Lock, `VisualViewport`, HDR dynamic-range, and IndexedDB guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 54. QUIC/GREASE Coherence & Wasm/Font Visibility Guard

Added in `v0.1.0-alpha.71` to report per-profile QUIC Initial packet padding, HTTP/3 GREASE frame and setting anchoring, and Fetch `keepalive` first-party isolation (FPI) partitioning metrics across active profiles, and to audit per-profile WebAssembly linear memory page clamping, bundled font-visibility enforcement, WebGPU storage-texture format anchoring, and `scrollend` event timing coarsening metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/quic-grease-coherence`
Returns per-profile QUIC Initial packet padding, HTTP/3 GREASE anchoring, and Fetch `keepalive` first-party isolation (FPI) partitioning metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `quic_initial_padded` (boolean): `true` when QUIC Initial datagrams are padded to a consistent profile-level transport baseline
    - `http3_grease_anchored` (boolean): `true` when HTTP/3 GREASE frame, setting, and transport-parameter identifiers are anchored to a consistent profile-level configuration
    - `fetch_keepalive_fpi_partitioned` (boolean): `true` when Fetch `keepalive` requests enforce first-party isolation (FPI) connection and credential partitioning per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC Initial padding, HTTP/3 GREASE anchoring, and Fetch `keepalive` FPI partitioning
    - `coherent_profiles` (integer): number of active profiles operating with full QUIC Initial padding, HTTP/3 GREASE anchoring, and Fetch `keepalive` FPI partitioning enabled
    - `coherence_pct` (number): percentage of active profiles covered by full QUIC Initial, HTTP/3 GREASE, and Fetch `keepalive` coherence (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/wasm-font-visibility-guard`
Returns per-profile WebAssembly linear memory page clamping, bundled font-visibility enforcement, WebGPU storage-texture format anchoring, and `scrollend` event timing coarsening metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `wasm_memory_pages_clamped` (boolean): `true` when WebAssembly linear memory maximum page limits and allocation metadata are clamped per profile
    - `bundled_font_visibility_enforced` (boolean): `true` when font enumeration and CSS font matching are restricted to the profile's bundled font visibility set
    - `storage_texture_format_anchored` (boolean): `true` when WebGPU storage-texture format capabilities are anchored to a consistent profile-level baseline
    - `scrollend_timing_coarsened` (boolean): `true` when `scrollend` event dispatch timestamps and debounce intervals are coarsened per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebAssembly memory page clamping, bundled font-visibility enforcement, storage-texture format anchoring, and `scrollend` timing coarsening
    - `guarded_profiles` (integer): number of active profiles operating with full WebAssembly memory page clamping, bundled font-visibility enforcement, storage-texture format anchoring, and `scrollend` timing coarsening enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebAssembly memory, bundled font-visibility, storage-texture format, and `scrollend` timing guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 55. QUIC Spin-Bit/Settings Guard & DTLS/Relaxed-SIMD Audit

Added in `v0.1.0-alpha.72` to report per-profile QUIC latency spin-bit zeroing, HTTP/2 `SETTINGS` frame ordering validation, and HTTP `103 Early Hints` first-party isolation (FPI) partitioning metrics across active profiles, and to audit per-profile WebRTC DTLS ephemeral certificate per-FPI isolation, WebAssembly Relaxed SIMD gating, `IntersectionObserver` timing coarsening, and Speculation Rules first-party isolation (FPI) gating metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/quic-spinbit-settings-guard`
Returns per-profile QUIC latency spin-bit zeroing, HTTP/2 `SETTINGS` frame ordering validation, and HTTP `103 Early Hints` first-party isolation (FPI) partitioning metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `quic_spin_bit_zeroed` (boolean): `true` when the QUIC transport latency spin bit is unconditionally zeroed per profile
    - `http2_settings_order_valid` (boolean): `true` when HTTP/2 `SETTINGS` frame parameter ordering matches each profile's anchored transport baseline
    - `early_hints_fpi_partitioned` (boolean): `true` when HTTP `103 Early Hints` preload and preconnect hints enforce first-party isolation (FPI) partitioning per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC spin-bit zeroing, HTTP/2 `SETTINGS` ordering validation, and `103 Early Hints` FPI partitioning
    - `guarded_profiles` (integer): number of active profiles operating with full QUIC spin-bit zeroing, valid HTTP/2 `SETTINGS` frame ordering, and `103 Early Hints` FPI partitioning enabled
    - `guard_pct` (number): percentage of active profiles covered by full QUIC spin-bit, HTTP/2 `SETTINGS` ordering, and `103 Early Hints` guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/dtls-relaxed-simd-audit`
Returns per-profile DTLS ephemeral certificate first-party isolation (FPI), WebAssembly Relaxed SIMD gating, `IntersectionObserver` timing coarsening, and Speculation Rules first-party isolation (FPI) gating metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `dtls_ephemeral_per_fpi` (boolean): `true` when WebRTC DTLS ephemeral certificates are isolated per first-party isolation (FPI) partition per profile
    - `wasm_relaxed_simd_gated` (boolean): `true` when WebAssembly Relaxed SIMD instructions are gated to prevent microarchitectural hardware differentiation per profile
    - `intersection_timing_coarsened` (boolean): `true` when `IntersectionObserver` callback timestamps and delivery cadence are coarsened per profile
    - `speculation_rules_fpi_gated` (boolean): `true` when Speculation Rules prefetch and prerender triggers enforce first-party isolation (FPI) gating per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for DTLS ephemeral FPI isolation, WebAssembly Relaxed SIMD gating, `IntersectionObserver` timing coarsening, and Speculation Rules FPI gating
    - `audited_profiles` (integer): number of active profiles operating with full DTLS ephemeral FPI isolation, WebAssembly Relaxed SIMD gating, `IntersectionObserver` timing coarsening, and Speculation Rules FPI gating enabled
    - `audit_pct` (number): percentage of active profiles covered by full DTLS ephemeral, WebAssembly Relaxed SIMD, `IntersectionObserver` timing, and Speculation Rules audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 56. Vault Key Rotation Audit & Relay DNS Leak Guard

Added in `v0.1.0-alpha.73` to report per-profile AES-256-GCM AEAD cipher enforcement, Argon2 key-derivation hardening, and zero-knowledge passphrase isolation metrics across active profiles, and to audit per-profile SOCKS5h remote DNS enforcement, DNS-over-HTTPS (DoH) first-party isolation (FPI) circuit isolation, WebRTC local IP masking, and DNS prefetch disabling metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/vault-key-rotation-audit`
Returns per-profile AES-256-GCM AEAD cipher enforcement, Argon2 key-derivation hardening, and zero-knowledge passphrase isolation metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `aead_cipher_aes256_gcm` (boolean): `true` when vault key rotation and encrypted record storage enforce the AES-256-GCM authenticated encryption with associated data (AEAD) cipher per profile
    - `argon2_kdf_hardened` (boolean): `true` when vault master key derivation uses hardened Argon2 memory-hard parameters per profile
    - `zero_knowledge_passphrase_isolated` (boolean): `true` when user vault passphrases remain strictly isolated locally without plaintext persistence or external transmission per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for AES-256-GCM AEAD cipher enforcement, Argon2 KDF hardening, and zero-knowledge passphrase isolation
    - `audited_profiles` (integer): number of active profiles operating with full AES-256-GCM AEAD cipher enforcement, Argon2 KDF hardening, and zero-knowledge passphrase isolation enabled
    - `audit_pct` (number): percentage of active profiles covered by full vault key rotation audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/relay-dns-leak-guard`
Returns per-profile SOCKS5h remote DNS resolution enforcement, DNS-over-HTTPS (DoH) first-party isolation (FPI) circuit isolation, WebRTC local IP masking, and DNS prefetch disabling metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `socks5h_remote_dns_enforced` (boolean): `true` when proxied relay connections enforce `socks5h` remote hostname resolution so DNS queries do not leak to local resolvers per profile
    - `doh_fpi_circuit_isolated` (boolean): `true` when DNS-over-HTTPS (DoH) queries are isolated across separate circuits per first-party isolation (FPI) partition per profile
    - `webrtc_local_ip_masked` (boolean): `true` when WebRTC ICE candidate gathering masks local interface IP addresses behind mDNS hostnames or relay-only candidates per profile
    - `dns_prefetch_disabled` (boolean): `true` when speculative DNS prefetching is disabled to prevent unprompted resolver queries per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for SOCKS5h remote DNS enforcement, DoH FPI circuit isolation, WebRTC local IP masking, and DNS prefetch disabling
    - `guarded_profiles` (integer): number of active profiles operating with full SOCKS5h remote DNS enforcement, DoH FPI circuit isolation, WebRTC local IP masking, and DNS prefetch disabling enabled
    - `guard_pct` (number): percentage of active profiles covered by full relay DNS leak guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 57. TLS Key-Share/Web-Locks Guard & ResizeObserver/Text Audit

Added in `v0.1.0-alpha.74` to report per-profile TLS 1.3 `key_share` extension ordering anchoring, Web Locks API first-party isolation (FPI) partitioning, and Shared Storage API disabling metrics across active profiles, and to audit per-profile `ResizeObserver` entry quantization, Canvas `TextMetrics` quantization, CSS `font-feature-settings` anchoring, and WebRTC ICE ephemeral `ufrag` isolation metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/tls-keyshare-weblocks-guard`
Returns per-profile TLS 1.3 `key_share` extension ordering anchoring, Web Locks API first-party isolation (FPI) partitioning, and Shared Storage API disabling metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `tls_key_share_order_anchored` (boolean): `true` when TLS 1.3 ClientHello `key_share` group ordering is anchored to a consistent profile-level transport baseline
    - `web_locks_fpi_partitioned` (boolean): `true` when Web Locks API lock namespaces enforce first-party isolation (FPI) partitioning per profile
    - `shared_storage_disabled` (boolean): `true` when the Shared Storage API and cross-site worklet storage are disabled per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for TLS `key_share` ordering anchoring, Web Locks FPI partitioning, and Shared Storage disabling
    - `guarded_profiles` (integer): number of active profiles operating with full TLS `key_share` ordering anchoring, Web Locks FPI partitioning, and Shared Storage disabling enabled
    - `guard_pct` (number): percentage of active profiles covered by full TLS `key_share`, Web Locks, and Shared Storage guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/resize-observer-text-audit`
Returns per-profile `ResizeObserver` geometry quantization, Canvas `TextMetrics` quantization, CSS `font-feature-settings` anchoring, and WebRTC ICE ephemeral `ufrag` isolation metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `resize_observer_quantized` (boolean): `true` when `ResizeObserver` content-box and border-box dimensions are quantized to coarsened bounds per profile
    - `canvas_text_metrics_quantized` (boolean): `true` when Canvas 2D `measureText()` `TextMetrics` bounding boxes and advances are quantized per profile
    - `font_feature_settings_anchored` (boolean): `true` when CSS `font-feature-settings` OpenType shaping defaults are anchored to a consistent profile-level baseline
    - `ice_ephemeral_ufrag_isolated` (boolean): `true` when WebRTC ICE ephemeral `ufrag` credentials are regenerated and isolated per session and first-party isolation (FPI) partition per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for `ResizeObserver` quantization, Canvas `TextMetrics` quantization, `font-feature-settings` anchoring, and ICE ephemeral `ufrag` isolation
    - `audited_profiles` (integer): number of active profiles operating with full `ResizeObserver` quantization, Canvas `TextMetrics` quantization, `font-feature-settings` anchoring, and ICE ephemeral `ufrag` isolation enabled
    - `audit_pct` (number): percentage of active profiles covered by full `ResizeObserver`, Canvas `TextMetrics`, `font-feature-settings`, and ICE ephemeral `ufrag` audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 58. Privacy Sandbox/FPI Guard & LoAF/QUIC Datagram Audit

Added in `v0.1.0-alpha.75` to report per-profile Topics API disabling, Fenced Frames first-party isolation (FPI) gating, and Private State / Trust Tokens API disabling metrics across active profiles, and to audit per-profile Long Animation Frames (LoAF) timing coarsening, QUIC `DATAGRAM` frame MTU clamping, TLS 1.3 `signature_algorithms` extension ordering anchoring, and WebGL/WebGPU texture sampler anisotropy anchoring metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/privacy-sandbox-fpi-guard`
Returns per-profile Topics API disabling, Fenced Frames first-party isolation (FPI) gating, and Private State / Trust Tokens API disabling metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `topics_api_disabled` (boolean): `true` when the Topics API (`document.browsingTopics()` and `Sec-Browsing-Topics` request headers) is disabled per profile
    - `fenced_frames_fpi_gated` (boolean): `true` when Fenced Frames (`<fencedframe>`) enforce first-party isolation (FPI) partitioning and cross-site communication gating per profile
    - `trust_tokens_disabled` (boolean): `true` when the Trust Tokens / Private State Tokens API (`hasPrivateToken()`, `Sec-Private-State-Token` headers) is disabled per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Topics API disabling, Fenced Frames FPI gating, and Trust Tokens disabling
    - `guarded_profiles` (integer): number of active profiles operating with full Topics API disabling, Fenced Frames FPI gating, and Trust Tokens disabling enabled
    - `guard_pct` (number): percentage of active profiles covered by full Topics API, Fenced Frames FPI, and Trust Tokens guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/loaf-quic-datagram-audit`
Returns per-profile Long Animation Frames (LoAF) timing coarsening, QUIC `DATAGRAM` frame MTU clamping, TLS 1.3 `signature_algorithms` extension ordering anchoring, and texture sampler anisotropy anchoring metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `loaf_timing_coarsened` (boolean): `true` when Long Animation Frames (`PerformanceLongAnimationFrameTiming`) entry timestamps, durations, and script attribution timings are coarsened per profile
    - `quic_datagram_mtu_clamped` (boolean): `true` when QUIC `DATAGRAM` frame maximum transmission unit (MTU) advertisements (`max_datagram_frame_size`) are clamped to a consistent profile-level baseline
    - `tls_sigalgs_order_anchored` (boolean): `true` when TLS 1.3 ClientHello `signature_algorithms` extension ordering is anchored to a consistent profile-level transport baseline
    - `sampler_anisotropy_anchored` (boolean): `true` when WebGL `EXT_texture_filter_anisotropic` and WebGPU texture sampler maximum anisotropy limits are anchored to a consistent profile-level baseline
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for LoAF timing coarsening, QUIC `DATAGRAM` MTU clamping, TLS `signature_algorithms` ordering anchoring, and sampler anisotropy anchoring
    - `audited_profiles` (integer): number of active profiles operating with full LoAF timing coarsening, QUIC `DATAGRAM` MTU clamping, TLS `signature_algorithms` ordering anchoring, and sampler anisotropy anchoring enabled
    - `audit_pct` (number): percentage of active profiles covered by full LoAF timing, QUIC `DATAGRAM` MTU, TLS `signature_algorithms`, and sampler anisotropy audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 59. CSS Media/Font-Synthesis Guard & WebRTC/WasmGC Audit

Added in `v0.1.0-alpha.76` to report per-profile CSS `prefers-reduced-motion` media query anchoring, CSS `font-synthesis` clamping, and SVG current transformation matrix (CTM) quantization metrics across active profiles, and to audit per-profile WebRTC Encoded Transform timing coarsening, WebAssembly GC (WasmGC) timing clamping, Web Audio HRTF anchoring, and `Intl.DisplayNames` anchoring metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/css-media-font-synthesis-guard`
Returns per-profile CSS `prefers-reduced-motion` media query anchoring, CSS `font-synthesis` clamping, and SVG current transformation matrix (CTM) quantization metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `prefers_reduced_motion_anchored` (boolean): `true` when CSS `prefers-reduced-motion` media query evaluation is anchored to a consistent profile-level baseline
    - `font_synthesis_clamped` (boolean): `true` when CSS `font-synthesis` (`font-synthesis-weight`, `font-synthesis-style`, `font-synthesis-small-caps`) fallback rendering behavior is clamped to a consistent profile-level baseline
    - `svg_ctm_quantized` (boolean): `true` when SVG current transformation matrix (`getCTM()` / `getScreenCTM()`) coordinate values are quantized to coarsened bounds per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for `prefers-reduced-motion` anchoring, `font-synthesis` clamping, and SVG CTM quantization
    - `guarded_profiles` (integer): number of active profiles operating with full `prefers-reduced-motion` anchoring, `font-synthesis` clamping, and SVG CTM quantization enabled
    - `guard_pct` (number): percentage of active profiles covered by full CSS `prefers-reduced-motion`, `font-synthesis`, and SVG CTM guard protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/webrtc-wasm-gc-audit`
Returns per-profile WebRTC Encoded Transform timing coarsening, WebAssembly GC (WasmGC) timing clamping, Web Audio HRTF anchoring, and `Intl.DisplayNames` anchoring metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `webrtc_encoded_transform_coarsened` (boolean): `true` when WebRTC Encoded Transform (`RTCRtpScriptTransform`) frame metadata timestamps and packet timing deltas are coarsened per profile
    - `wasm_gc_timing_clamped` (boolean): `true` when WebAssembly Garbage Collection (WasmGC) allocation and collection timing side channels are clamped per profile
    - `webaudio_hrtf_anchored` (boolean): `true` when Web Audio API `PannerNode` HRTF (`panningModel: "HRTF"`) impulse-response processing outputs are anchored to a consistent profile-level baseline
    - `intl_display_names_anchored` (boolean): `true` when `Intl.DisplayNames` localized region, language, script, and currency label outputs are anchored to a consistent profile-level locale baseline
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebRTC Encoded Transform coarsening, WasmGC timing clamping, Web Audio HRTF anchoring, and `Intl.DisplayNames` anchoring
    - `audited_profiles` (integer): number of active profiles operating with full WebRTC Encoded Transform coarsening, WasmGC timing clamping, Web Audio HRTF anchoring, and `Intl.DisplayNames` anchoring enabled
    - `audit_pct` (number): percentage of active profiles covered by full WebRTC Encoded Transform, WasmGC timing, Web Audio HRTF, and `Intl.DisplayNames` audit protections (`0.0` to `100.0`)
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 60. SVG/TLS-Record Guard & WebGPU/Subgrid/FPI Audit

Added in `v0.1.0-alpha.77` (`MIT OR Apache-2.0`) to report per-profile SVG path geometry quantization, TLS record size limit clamping, TLS certificate compression algorithm anchoring, and QUIC `active_connection_id_limit` anchoring metrics across active profiles, and to audit per-profile WebGPU compute workgroup limit anchoring, CSS Subgrid and backdrop/filter blur rendering coherence, first-party isolation (FPI) Storage Access and Interest Group partitioning, and WebRTC ICE round-trip time (RTT) coarsening metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/svg-tls-record-guard`
Returns per-profile SVG path geometry quantization, TLS record size limit clamping, TLS certificate compression algorithm anchoring, and QUIC connection ID limit anchoring metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `svg_path_quantized` (boolean): `true` when SVG `SVGGeometryElement` path length and point-at-length (`getTotalLength()`, `getPointAtLength()`) measurements are quantized to coarsened bounds per profile
    - `tls_record_size_clamped` (boolean): `true` when TLS 1.3 `record_size_limit` extension advertisements and outbound record payload sizes are clamped to a consistent profile-level transport baseline
    - `tls_cert_compression_anchored` (boolean): `true` when TLS 1.3 `compress_certificate` extension algorithm lists are anchored to a consistent profile-level transport baseline
    - `quic_cid_limit_anchored` (boolean): `true` when QUIC `active_connection_id_limit` transport parameter advertisements are anchored to a consistent profile-level baseline
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for SVG path quantization, TLS record size clamping, TLS certificate compression anchoring, and QUIC CID limit anchoring
    - `guarded_profiles` (integer): number of active profiles operating with full SVG path quantization, TLS record size clamping, TLS certificate compression anchoring, and QUIC CID limit anchoring enabled
    - `guard_pct` (number): percentage of active profiles covered by full SVG path, TLS record size, TLS certificate compression, and QUIC CID limit guard protections (`0.0` to `100.0`)
    ```json
    {
      "svg_path_quantized": true,
      "tls_record_size_clamped": true,
      "tls_cert_compression_anchored": true,
      "quic_cid_limit_anchored": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/webgpu-subgrid-fpi-audit`
Returns per-profile WebGPU compute workgroup limit anchoring, CSS Subgrid and blur rendering coherence, first-party isolation (FPI) storage and interest isolation, and WebRTC ICE RTT coarsening metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `webgpu_workgroup_anchored` (boolean): `true` when WebGPU `GPUSupportedLimits` compute workgroup size, invocation, and storage limits are anchored to a consistent profile-level baseline
    - `css_subgrid_blur_coherent` (boolean): `true` when CSS Grid Level 2 `subgrid` track sizing and blur filter (`filter: blur()`, `backdrop-filter`) subpixel outputs remain coherent with profile-level rendering bounds
    - `fpi_storage_interest_isolated` (boolean): `true` when browser storage partitioning and interest-based group/bidding state enforce strict first-party isolation (FPI) boundaries per profile
    - `webrtc_ice_rtt_coarsened` (boolean): `true` when WebRTC `RTCIceCandidatePairStats` current and total round-trip time (RTT) measurements are coarsened to prevent network-timing correlation per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU workgroup anchoring, CSS subgrid/blur coherence, FPI storage/interest isolation, and WebRTC ICE RTT coarsening
    - `audited_profiles` (integer): number of active profiles operating with full WebGPU workgroup anchoring, CSS subgrid/blur coherence, FPI storage/interest isolation, and WebRTC ICE RTT coarsening enabled
    - `audit_pct` (number): percentage of active profiles covered by full WebGPU workgroup, CSS subgrid/blur, FPI storage/interest, and WebRTC ICE RTT audit protections (`0.0` to `100.0`)
    ```json
    {
      "webgpu_workgroup_anchored": true,
      "css_subgrid_blur_coherent": true,
      "fpi_storage_interest_isolated": true,
      "webrtc_ice_rtt_coarsened": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 61. Vault Passphrase Hygiene & Relay Circuit Entropy Audit

Added in `v0.1.0-alpha.78` (`MIT OR Apache-2.0`) to report per-profile credential vault key-derivation enforcement, AES-256-GCM nonce uniqueness, portable bundle zero-plaintext guarantees, and key material zeroization on drop across active profiles, and to audit per-profile SOCKS5 remote DNS enforcement, per-profile relay circuit isolation, ephemeral relay port randomization, and plaintext proxy leak prevention metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/vault-passphrase-hygiene`
Returns per-profile vault passphrase key-derivation enforcement, AES-256-GCM nonce uniqueness, portable bundle zero-plaintext verification, and key zeroization-on-drop hygiene metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `argon2id_or_pbkdf2_enforced` (boolean): `true` when vault master passphrase key derivation strictly enforces Argon2id or high-iteration PBKDF2-HMAC-SHA256 per profile
    - `aes256_gcm_nonce_unique` (boolean): `true` when every AES-256-GCM vault encryption operation generates a fresh, cryptographically random unique nonce with zero nonce reuse per profile
    - `portable_bundle_zero_plaintext` (boolean): `true` when exported portable profile bundles contain zero unencrypted secrets, passphrases, or plaintext credential payloads per profile
    - `key_zeroize_on_drop` (boolean): `true` when in-memory derived vault keys and passphrase buffers are explicitly zeroized on scope exit or profile teardown
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Argon2id/PBKDF2 enforcement, AES-256-GCM nonce uniqueness, portable bundle zero-plaintext, and key zeroization-on-drop
    - `hygienic_profiles` (integer): number of active profiles operating with full vault passphrase key-derivation, AES-256-GCM nonce uniqueness, portable bundle zero-plaintext, and key zeroization-on-drop hygiene enabled
    - `hygiene_pct` (number): percentage of active profiles covered by full vault passphrase hygiene protections (`0.0` to `100.0`)
    ```json
    {
      "argon2id_or_pbkdf2_enforced": true,
      "aes256_gcm_nonce_unique": true,
      "portable_bundle_zero_plaintext": true,
      "key_zeroize_on_drop": true,
      "total_profiles": 1,
      "hygienic_profiles": 1,
      "hygiene_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/relay-circuit-entropy-audit`
Returns per-profile SOCKS5 remote DNS enforcement, per-profile circuit isolation, ephemeral relay port randomization, and plaintext proxy leak prevention audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Responses:**
  - **`200 OK`**
    - `socks5_remote_dns_enforced` (boolean): `true` when SOCKS5 proxy routing enforces remote hostname resolution (`socks5h://`) so DNS lookups never leak locally per profile
    - `circuit_per_profile_isolated` (boolean): `true` when each active profile maintains an isolated relay circuit with independent stream and credential separation
    - `relay_ephemeral_port_randomized` (boolean): `true` when outbound relay connections randomize ephemeral source ports to resist cross-session correlation per profile
    - `no_plaintext_proxy_leak` (boolean): `true` when relay and proxy transports prevent plaintext DNS, SNI, or fallback direct-socket leaks outside the configured tunnel per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for SOCKS5 remote DNS enforcement, per-profile circuit isolation, relay ephemeral port randomization, and plaintext proxy leak prevention
    - `audited_profiles` (integer): number of active profiles operating with full SOCKS5 remote DNS enforcement, per-profile circuit isolation, relay ephemeral port randomization, and plaintext proxy leak prevention enabled
    - `audit_pct` (number): percentage of active profiles covered by full SOCKS5 remote DNS, per-profile circuit isolation, relay ephemeral port randomization, and plaintext proxy leak audit protections (`0.0` to `100.0`)
    ```json
    {
      "socks5_remote_dns_enforced": true,
      "circuit_per_profile_isolated": true,
      "relay_ephemeral_port_randomized": true,
      "no_plaintext_proxy_leak": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 62. Canvas Text Metrics Guard & HTTP/3 QPACK Entropy Audit

Added in Wave 25 (`v0.1.0-alpha.79`, `MIT OR Apache-2.0`) to report per-profile Canvas `TextMetrics` quarter-pixel subpixel quantization, font bounding-box clamping, non-finite metric rejection, and bundled font metrics coherence across active profiles, and to audit per-profile HTTP/3 QPACK dynamic table capacity capping, QPACK blocked-stream bounding, canonical QUIC transport parameter ordering, and ALPN `h3`/GREASE coherence metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/canvas-text-metrics-guard`
Returns per-profile Canvas `TextMetrics` quarter-pixel quantization, font bounding-box clamping, non-finite metric rejection, and bundled font metrics coherence metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/canvas-text-metrics-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `subpixel_quarter_px_quantized` (boolean): `true` when Canvas 2D `measureText()` advance width and glyph metric outputs are quantized to `0.25px` (quarter-pixel) increments per profile
    - `font_bounding_box_clamped` (boolean): `true` when `fontBoundingBoxAscent`, `fontBoundingBoxDescent`, and actual bounding-box extents are clamped to consistent profile-level bounds
    - `non_finite_metrics_rejected` (boolean): `true` when `NaN` or infinite floating-point text metric values are rejected or normalized before reaching script callers per profile
    - `bundled_font_metrics_coherent` (boolean): `true` when reported Canvas text metrics remain coherent with the profile's bundled font catalog rather than host-installed system fonts
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Canvas text metrics guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full quarter-pixel quantization, font bounding-box clamping, non-finite metric rejection, and bundled font metrics coherence enabled
    - `guard_pct` (number): percentage of active profiles covered by full Canvas text metrics guard protections (`0.0` to `100.0`)
    ```json
    {
      "subpixel_quarter_px_quantized": true,
      "font_bounding_box_clamped": true,
      "non_finite_metrics_rejected": true,
      "bundled_font_metrics_coherent": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/http3-qpack-entropy-audit`
Returns per-profile HTTP/3 QPACK dynamic table capping, QPACK blocked-stream bounding, canonical QUIC transport parameter ordering, and ALPN `h3`/GREASE coherence audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/http3-qpack-entropy-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `qpack_dynamic_table_capped` (boolean): `true` when HTTP/3 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` is capped to a consistent profile-level upper bound to limit header-compression state entropy
    - `qpack_blocked_streams_bounded` (boolean): `true` when HTTP/3 `SETTINGS_QPACK_BLOCKED_STREAMS` is bounded to a consistent profile-level ceiling
    - `quic_transport_params_canonical` (boolean): `true` when outbound QUIC transport parameters are emitted in a canonical, deterministic profile-level set and ordering
    - `alpn_h3_grease_coherent` (boolean): `true` when TLS ALPN `h3` negotiation and HTTP/3 GREASE frame/setting advertisements remain coherent across connections per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for HTTP/3 QPACK and QUIC transport entropy audit protections
    - `audited_profiles` (integer): number of active profiles operating with full QPACK dynamic table capping, QPACK blocked-stream bounding, canonical QUIC transport parameters, and ALPN `h3`/GREASE coherence enabled
    - `audit_pct` (number): percentage of active profiles covered by full HTTP/3 QPACK and QUIC transport entropy audit protections (`0.0` to `100.0`)
    ```json
    {
      "qpack_dynamic_table_capped": true,
      "qpack_blocked_streams_bounded": true,
      "quic_transport_params_canonical": true,
      "alpn_h3_grease_coherent": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 63. Web Audio FFT Entropy Guard & QUIC Transport Order Audit

Added in Wave 26 (`v0.1.0-alpha.80`, `MIT OR Apache-2.0`) to report per-profile Web Audio FFT bin decibel clamping, deterministic `BiquadFilterNode` frequency-response evaluation, seeded `OfflineAudioContext` noise injection, and OS-coherent audio sample-rate reporting across active profiles, and to audit per-profile canonical QUIC transport parameter ordering, bounded GREASE transport parameter randomization, quantized `initial_max_data` limits, and disabled 0-RTT early-data replay metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webaudio-fft-entropy-guard`
Returns per-profile Web Audio FFT bin dB clamping, deterministic biquad filter response, seeded `OfflineAudioContext` noise, and OS-coherent sample-rate guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webaudio-fft-entropy-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `fft_bin_db_clamped` (boolean): `true` when `AnalyserNode` FFT frequency-bin decibel outputs (`getFloatFrequencyData` / `getByteFrequencyData`) are clamped to bounded, quantized profile-level ranges
    - `biquad_response_deterministic` (boolean): `true` when `BiquadFilterNode.getFrequencyResponse()` produces deterministic, platform-normalized magnitude and phase curves per profile
    - `offline_context_noise_seeded` (boolean): `true` when `OfflineAudioContext` rendered PCM buffers apply per-profile/per-site deterministically seeded low-amplitude noise to resist audio-stack fingerprinting
    - `sample_rate_os_coherent` (boolean): `true` when reported `AudioContext.sampleRate` values remain coherent with the profile's declared OS audio configuration rather than leaking host hardware rates
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Web Audio FFT entropy guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full FFT bin dB clamping, deterministic biquad responses, seeded `OfflineAudioContext` noise, and OS-coherent sample-rate reporting enabled
    - `guard_pct` (number): percentage of active profiles covered by full Web Audio FFT entropy guard protections (`0.0` to `100.0`)
    ```json
    {
      "fft_bin_db_clamped": true,
      "biquad_response_deterministic": true,
      "offline_context_noise_seeded": true,
      "sample_rate_os_coherent": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/quic-transport-order-audit`
Returns per-profile canonical QUIC transport parameter ordering, bounded GREASE parameter randomization, quantized `initial_max_data` limits, and disabled 0-RTT replay audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/quic-transport-order-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `transport_params_canonical` (boolean): `true` when outbound QUIC transport parameters are serialized in a canonical, profile-consistent set and ordering
    - `grease_param_randomized_bounded` (boolean): `true` when QUIC GREASE transport parameter identifiers and payload lengths are randomized within bounded profile-level limits
    - `initial_max_data_quantized` (boolean): `true` when QUIC `initial_max_data` flow-control limits are quantized to standardized profile-level buckets to prevent transport-parameter entropy leaks
    - `zero_rtt_replay_disabled` (boolean): `true` when QUIC 0-RTT early-data session resumption and replayable early-data tickets are disabled per profile
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC transport parameter ordering and replay-hardening audit protections
    - `audited_profiles` (integer): number of active profiles operating with full canonical transport parameter ordering, bounded GREASE randomization, quantized `initial_max_data`, and disabled 0-RTT replay enabled
    - `audit_pct` (number): percentage of active profiles covered by full QUIC transport order audit protections (`0.0` to `100.0`)
    ```json
    {
      "transport_params_canonical": true,
      "grease_param_randomized_bounded": true,
      "initial_max_data_quantized": true,
      "zero_rtt_replay_disabled": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 64. WebGPU Workgroup Isolation Guard & First-Party Isolation Tokens/Locks Audit

Added in Wave 27 (`v0.1.0-alpha.81`, `MIT OR Apache-2.0`) to report per-profile WebGPU workgroup storage bucketing, coarsened `GPUBuffer.mapAsync()` timing, masked adapter feature tiers, and clamped shader uniform vector limits across active profiles, and to audit per-profile first-party-isolated Private State Tokens partitioning, Topics API epoch isolation, storage-keyed Web Locks partitioning, and FedCM sign-in status partitioning metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgpu-workgroup-isolation-guard`
Returns per-profile WebGPU workgroup storage bucketing, coarsened `GPUBuffer.mapAsync()` completion timing, masked adapter feature tiers, and clamped shader uniform vector guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgpu-workgroup-isolation-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `workgroup_storage_bucketed` (boolean): `true` when WebGPU `maxComputeWorkgroupStorageSize` and workgroup invocation limits are bucketed to standardized profile-level tiers rather than exposing raw GPU hardware capacities
    - `buffer_map_async_coarsened` (boolean): `true` when `GPUBuffer.mapAsync()` resolution timestamps and readback latency are coarsened to reduce GPU timing side-channel resolution per profile
    - `adapter_feature_tier_masked` (boolean): `true` when `GPUAdapter.features` and adapter capability tiers are masked to a profile-consistent baseline set
    - `shader_uniform_vectors_clamped` (boolean): `true` when shader uniform buffer binding and vector limits (`maxUniformBufferBindingSize`, `maxInterStageShaderComponents`) are clamped to uniform profile-level ceilings
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU workgroup isolation guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full workgroup storage bucketing, coarsened `mapAsync()` timing, masked adapter feature tiers, and clamped shader uniform vectors enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebGPU workgroup isolation guard protections (`0.0` to `100.0`)
    ```json
    {
      "workgroup_storage_bucketed": true,
      "buffer_map_async_coarsened": true,
      "adapter_feature_tier_masked": true,
      "shader_uniform_vectors_clamped": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/fpi-tokens-locks-audit`
Returns per-profile first-party-isolated Private State Tokens partitioning, Topics API epoch isolation, storage-keyed Web Locks partitioning, and FedCM sign-in status partitioning audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/fpi-tokens-locks-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `private_state_tokens_partitioned` (boolean): `true` when Private State Tokens issuance, redemption state, and redemption records are strictly partitioned by top-level site and profile
    - `topics_api_epoch_isolated` (boolean): `true` when Topics API epoch computations and observed topic histories are isolated per profile and top-level context (or disabled per privacy policy) without cross-site leakage
    - `web_locks_storage_keyed` (boolean): `true` when Web Locks API (`navigator.locks`) lock namespaces are keyed by the full partitioned storage key (`top-level site + origin`) per profile
    - `fedcm_signin_status_partitioned` (boolean): `true` when FedCM Identity Provider sign-in status flags and session state are partitioned by top-level site and profile to prevent cross-site login-state tracking
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for first-party isolation tokens and locks audit protections
    - `audited_profiles` (integer): number of active profiles operating with full Private State Tokens partitioning, Topics API epoch isolation, storage-keyed Web Locks, and partitioned FedCM sign-in status enabled
    - `audit_pct` (number): percentage of active profiles covered by full first-party isolation tokens and locks audit protections (`0.0` to `100.0`)
    ```json
    {
      "private_state_tokens_partitioned": true,
      "topics_api_epoch_isolated": true,
      "web_locks_storage_keyed": true,
      "fedcm_signin_status_partitioned": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 65. WebGPU Storage Alignment Guard & Fonts COLR Palette Audit

Added in Wave 28 (`v0.1.0-alpha.82`, `MIT OR Apache-2.0`) to report per-profile WebGPU storage buffer offset alignment tiering, anchored uniform buffer alignment, masked bind group layout limits, and fixed dynamic offset granularity across active profiles, and to audit per-profile OpenType `COLR` v1 color palette clamping, OS emoji font isolation, active bundled font registry enforcement, and canonicalized fallback font family resolution metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgpu-storage-alignment-guard`
Returns per-profile WebGPU storage buffer offset alignment tiering, anchored uniform buffer alignment, masked bind group layout limits, and fixed dynamic offset granularity guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgpu-storage-alignment-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `storage_buffer_alignment_tiered` (boolean): `true` when WebGPU `minStorageBufferOffsetAlignment` is bucketed into standardized profile-level alignment tiers rather than exposing raw GPU hardware alignment values
    - `uniform_buffer_alignment_anchored` (boolean): `true` when WebGPU `minUniformBufferOffsetAlignment` is anchored to a uniform profile-consistent baseline alignment across adapters
    - `bind_group_layout_masked` (boolean): `true` when `GPUBindGroupLayout` binding counts and `maxBindGroups` / `maxBindingsPerBindGroup` limits are masked to a profile-consistent ceiling
    - `dynamic_offset_granularity_fixed` (boolean): `true` when dynamic storage and uniform buffer offset granularity limits (`maxDynamicUniformBuffersPerPipelineLayout`, `maxDynamicStorageBuffersPerPipelineLayout`) are fixed to standardized profile-level values
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU storage alignment guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full storage buffer alignment tiering, anchored uniform buffer alignment, masked bind group layouts, and fixed dynamic offset granularity enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebGPU storage alignment guard protections (`0.0` to `100.0`)
    ```json
    {
      "storage_buffer_alignment_tiered": true,
      "uniform_buffer_alignment_anchored": true,
      "bind_group_layout_masked": true,
      "dynamic_offset_granularity_fixed": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/fonts-colr-palette-audit`
Returns per-profile OpenType `COLR` v1 palette clamping, OS emoji font isolation, active bundled font registry enforcement, and canonicalized fallback font family audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/fonts-colr-palette-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `colr_v1_palette_clamped` (boolean): `true` when OpenType `COLR` v1 / `CPAL` color font palette entries and `@font-palette-values` overrides are clamped to a deterministic, profile-consistent baseline
    - `os_emoji_font_isolated` (boolean): `true` when host OS-specific emoji font glyphs and metrics are isolated from web content and replaced by a profile-uniform bundled emoji set
    - `bundled_font_registry_active` (boolean): `true` when font enumeration and CSS font matching resolve strictly against the profile's bundled font registry rather than arbitrary host-installed fonts
    - `fallback_family_canonicalized` (boolean): `true` when generic CSS fallback families (`serif`, `sans-serif`, `monospace`, `emoji`, `system-ui`) map to canonical, OS-coherent profile defaults
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for fonts `COLR` palette audit protections
    - `audited_profiles` (integer): number of active profiles operating with full `COLR` v1 palette clamping, OS emoji font isolation, active bundled font registry enforcement, and canonicalized fallback families enabled
    - `audit_pct` (number): percentage of active profiles covered by full fonts `COLR` palette audit protections (`0.0` to `100.0`)
    ```json
    {
      "colr_v1_palette_clamped": true,
      "os_emoji_font_isolated": true,
      "bundled_font_registry_active": true,
      "fallback_family_canonicalized": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 66. Scroll Timeline Privacy Guard & QUIC UDP Payload Audit

Added in Wave 29 (`v0.1.0-alpha.83`, `MIT OR Apache-2.0`) to report per-profile CSS Scroll Timeline progress coarsening, View Transitions `ready` promise timing quantization, deterministic `Path2D` winding-rule evaluation, and capped WebGL2 transform feedback limits across active profiles, and to audit per-profile QUIC `max_udp_payload_size` anchoring, canonical TLS ALPS codepoint ordering, anchored WebRTC SCTP maximum message size limits, and clamped WebAssembly Memory64 page ceilings. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/scroll-timeline-privacy-guard`
Returns per-profile CSS Scroll Timeline progress coarsening, View Transitions `ready` timing quantization, deterministic `Path2D` winding-rule evaluation, and capped WebGL2 transform feedback guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/scroll-timeline-privacy-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `scroll_timeline_progress_coarsened` (boolean): `true` when CSS `ScrollTimeline` / `ViewTimeline` progress values are coarsened to fixed quantization steps to limit subpixel scroll-geometry and momentum fingerprinting
    - `view_transition_ready_quantized` (boolean): `true` when `ViewTransition.ready` and `ViewTransition.finished` promise resolution timestamps are quantized to profile-level timing buckets to reduce compositor frame-timing side channels
    - `path2d_winding_rule_deterministic` (boolean): `true` when `Path2D` hit-testing (`isPointInPath`, `isPointInStroke`) and `"nonzero"` / `"evenodd"` winding-rule rasterization follow a deterministic, GPU-independent profile baseline
    - `webgl2_transform_feedback_capped` (boolean): `true` when WebGL2 transform feedback parameter ceilings (`MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS`, `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS`, `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS`) are capped to uniform profile-level values
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for scroll timeline privacy guard protections
    - `guarded_profiles` (integer): number of active profiles operating with full Scroll Timeline progress coarsening, quantized View Transitions `ready` timing, deterministic `Path2D` winding-rule evaluation, and capped WebGL2 transform feedback enabled
    - `guard_pct` (number): percentage of active profiles covered by full scroll timeline privacy guard protections (`0.0` to `100.0`)
    ```json
    {
      "scroll_timeline_progress_coarsened": true,
      "view_transition_ready_quantized": true,
      "path2d_winding_rule_deterministic": true,
      "webgl2_transform_feedback_capped": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/quic-udp-payload-audit`
Returns per-profile QUIC `max_udp_payload_size` anchoring, canonical TLS ALPS codepoint ordering, anchored WebRTC SCTP maximum message size limits, and clamped WebAssembly Memory64 page ceiling audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/quic-udp-payload-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `quic_max_udp_payload_anchored` (boolean): `true` when the QUIC `max_udp_payload_size` transport parameter is anchored to a standardized profile baseline rather than leaking host-interface MTU or NIC-specific payload sizes
    - `tls_alps_codepoint_ordered` (boolean): `true` when TLS Application-Layer Protocol Settings (ALPS) extension codepoints and negotiated protocol entries are serialized in a canonical, profile-consistent order
    - `webrtc_sctp_max_message_anchored` (boolean): `true` when WebRTC `RTCSctpTransport.maxMessageSize` and SDP `a=max-message-size` announcements are anchored to a uniform profile-level value
    - `wasm_memory64_pages_clamped` (boolean): `true` when WebAssembly Memory64 (`memory64`) maximum linear-memory page ceilings are clamped to a profile-consistent cap to prevent host RAM capacity probing
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC UDP payload audit protections
    - `audited_profiles` (integer): number of active profiles operating with full QUIC `max_udp_payload_size` anchoring, canonical TLS ALPS codepoint ordering, anchored WebRTC SCTP maximum message size, and clamped WebAssembly Memory64 pages enabled
    - `audit_pct` (number): percentage of active profiles covered by full QUIC UDP payload audit protections (`0.0` to `100.0`)
    ```json
    {
      "quic_max_udp_payload_anchored": true,
      "tls_alps_codepoint_ordered": true,
      "webrtc_sctp_max_message_anchored": true,
      "wasm_memory64_pages_clamped": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 67. WebGL2 Canvas Blur Guard & QUIC ACK FPI Audit

Added in Wave 30 (`v0.1.0-alpha.83`, verified in `v0.1.0-alpha.84`, `MIT OR Apache-2.0`) to report per-profile deterministic Canvas 2D blur kernel evaluation, clamped WebGPU vertex buffer stride limits, anchored variable font variation-axis defaults, and clamped WebGL2 color attachment ceilings across active profiles, and to audit per-profile QUIC `ack_delay_exponent` clamping, anchored TLS Delegated Credentials extension negotiation, first-party-isolated Fenced Frame URN partitioning, and coarsened Soft Navigation timing metrics. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgl2-canvas-blur-guard`
Returns per-profile deterministic Canvas 2D blur kernel evaluation, clamped WebGPU vertex buffer stride limits, anchored variable font variation-axis defaults, and clamped WebGL2 color attachment guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgl2-canvas-blur-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `canvas_blur_kernel_deterministic` (boolean): `true` when Canvas 2D Gaussian blur filter (`ctx.filter = "blur(...)"`) and shadow-blur convolution kernels evaluate deterministically across GPU drivers and rasterizers to prevent subpixel filter fingerprinting
    - `webgpu_vertex_stride_clamped` (boolean): `true` when WebGPU `maxVertexBufferArrayStride` and vertex attribute stride limits are clamped to standardized profile-level ceilings rather than exposing raw adapter hardware maxima
    - `variable_font_axis_anchored` (boolean): `true` when OpenType variable font `fvar` axis defaults (`wght`, `wdth`, `opsz`, `slnt`) and interpolated glyph metrics are anchored to a profile-consistent baseline
    - `webgl2_color_attachments_clamped` (boolean): `true` when WebGL2 framebuffer color attachment ceilings (`MAX_COLOR_ATTACHMENTS`, `MAX_DRAW_BUFFERS`) are clamped to uniform profile-level values
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGL2 canvas blur guard protections
    - `guarded_profiles` (integer): number of active profiles operating with deterministic Canvas 2D blur kernels, clamped WebGPU vertex strides, anchored variable font axes, and clamped WebGL2 color attachments enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebGL2 canvas blur guard protections (`0.0` to `100.0`)
    ```json
    {
      "canvas_blur_kernel_deterministic": true,
      "webgpu_vertex_stride_clamped": true,
      "variable_font_axis_anchored": true,
      "webgl2_color_attachments_clamped": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/quic-ack-fpi-audit`
Returns per-profile QUIC `ack_delay_exponent` clamping, anchored TLS Delegated Credentials negotiation, first-party-isolated Fenced Frame URN partitioning, and coarsened Soft Navigation timing audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/quic-ack-fpi-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `quic_ack_delay_exponent_clamped` (boolean): `true` when the QUIC `ack_delay_exponent` transport parameter is clamped to a standardized profile baseline rather than exposing host-stack timer granularity
    - `tls_delegated_credentials_anchored` (boolean): `true` when TLS 1.3 Delegated Credentials extension (`delegated_credentials`) algorithm offerings and serialization order are anchored to a uniform profile-level configuration
    - `fenced_frame_urn_partitioned` (boolean): `true` when Fenced Frame `urn:uuid` navigation configs and opaque-origin storage buckets are strictly partitioned by top-level first-party site under first-party isolation (FPI)
    - `soft_navigation_timing_coarsened` (boolean): `true` when Soft Navigation performance entries (`PerformanceObserver` `soft-navigation` timestamps and paint timings) are coarsened to fixed profile-level timing buckets
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC ACK FPI audit protections
    - `audited_profiles` (integer): number of active profiles operating with clamped QUIC `ack_delay_exponent`, anchored TLS Delegated Credentials, partitioned Fenced Frame URNs, and coarsened Soft Navigation timing enabled
    - `audit_pct` (number): percentage of active profiles covered by full QUIC ACK FPI audit protections (`0.0` to `100.0`)
    ```json
    {
      "quic_ack_delay_exponent_clamped": true,
      "tls_delegated_credentials_anchored": true,
      "fenced_frame_urn_partitioned": true,
      "soft_navigation_timing_coarsened": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.0
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 68. WebGPU ICE Jitter Guard & QUIC Stream FPI Audit

Added in Wave 30 (`v0.1.0-alpha.84`, `MIT OR Apache-2.0`) to report per-profile WebGPU `maxBindGroupsPlusVertexBuffers` tier clamping, WebRTC ICE candidate-pair RTT and jitter `2.0 ms` coarsening, Canvas 2D `imageSmoothingQuality` normalization, and bundled font `font-stretch` / `font-optical-sizing` anchoring across active profiles, and to audit per-profile QUIC `initial_max_stream_data_bidi_local` anchoring, TLS `supported_versions` GREASE coherence, first-party-isolated `SharedWorker` / `BroadcastChannel` storage-key partitioning, and `CacheStorage` opaque-response padding. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgpu-ice-jitter-guard`
Returns per-profile WebGPU `maxBindGroupsPlusVertexBuffers` tier clamping, WebRTC ICE pair RTT/jitter `2.0 ms` coarsening, Canvas `imageSmoothingQuality` normalization, and bundled font `font-stretch` / `font-optical-sizing` anchoring guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgpu-ice-jitter-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `webgpu_bind_groups_vertex_buffers_clamped` (boolean): `true` when WebGPU `maxBindGroupsPlusVertexBuffers` adapter limits are clamped to a standardized profile tier ceiling rather than exposing raw GPU hardware maxima
    - `webgpu_bind_groups_vertex_buffers_tier` (integer): active clamped tier ceiling for WebGPU `maxBindGroupsPlusVertexBuffers` (`24` low tier default, or `32` high tier)
    - `webrtc_ice_rtt_jitter_coarsened` (boolean): `true` when WebRTC ICE candidate-pair `currentRoundTripTime`, `totalRoundTripTime`, and inbound/outbound RTP `jitter` telemetry are coarsened to fixed quantization buckets
    - `webrtc_ice_jitter_quantum_ms` (number): coarsening quantum in milliseconds applied to WebRTC ICE candidate-pair RTT and jitter statistics (`2.00` ms default)
    - `canvas_image_smoothing_quality_normalized` (boolean): `true` when Canvas 2D `imageSmoothingQuality` (`"low"`, `"medium"`, `"high"`) resampling filters are normalized to a deterministic profile-level kernel to prevent scaler fingerprinting
    - `bundled_font_stretch_optical_anchored` (boolean): `true` when bundled font families anchor CSS `font-stretch` and `font-optical-sizing` metrics to a deterministic, OS-independent baseline
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU ICE jitter guard protections
    - `guarded_profiles` (integer): number of active profiles operating with clamped WebGPU `maxBindGroupsPlusVertexBuffers` tiers, `2.0 ms` WebRTC ICE RTT/jitter coarsening, normalized Canvas `imageSmoothingQuality`, and anchored bundled font `font-stretch` / `font-optical-sizing` enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebGPU ICE jitter guard protections (`0.00` to `100.00`)
    ```json
    {
      "webgpu_bind_groups_vertex_buffers_clamped": true,
      "webgpu_bind_groups_vertex_buffers_tier": 24,
      "webrtc_ice_rtt_jitter_coarsened": true,
      "webrtc_ice_jitter_quantum_ms": 2.00,
      "canvas_image_smoothing_quality_normalized": true,
      "bundled_font_stretch_optical_anchored": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.00
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/quic-stream-fpi-audit`
Returns per-profile QUIC `initial_max_stream_data_bidi_local` anchoring, TLS `supported_versions` GREASE coherence, first-party-isolated `SharedWorker` / `BroadcastChannel` storage-key partitioning, and `CacheStorage` opaque-response padding audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/quic-stream-fpi-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `quic_bidi_local_stream_data_anchored` (boolean): `true` when the QUIC `initial_max_stream_data_bidi_local` transport parameter is anchored to a standardized profile baseline rather than leaking host-specific flow-control window defaults
    - `tls_supported_versions_grease_coherent` (boolean): `true` when the TLS ClientHello `supported_versions` extension preserves coherent GREASE value placement and canonical protocol ordering matching the profile's target TLS fingerprint
    - `fpi_shared_worker_broadcast_partitioned` (boolean): `true` when `SharedWorker` instances and `BroadcastChannel` message buses are strictly partitioned by top-level first-party storage key under first-party isolation (FPI)
    - `fpi_cache_storage_opaque_padded` (boolean): `true` when cross-origin opaque responses stored in `CacheStorage` apply deterministic, first-party-isolated quota padding to prevent cross-site response-size side channels
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC stream FPI audit protections
    - `audited_profiles` (integer): number of active profiles operating with anchored QUIC `initial_max_stream_data_bidi_local`, coherent TLS `supported_versions` GREASE, FPI-partitioned `SharedWorker` / `BroadcastChannel` storage keys, and `CacheStorage` opaque-response padding enabled
    - `audit_pct` (number): percentage of active profiles covered by full QUIC stream FPI audit protections (`0.00` to `100.00`)
    ```json
    {
      "quic_bidi_local_stream_data_anchored": true,
      "tls_supported_versions_grease_coherent": true,
      "fpi_shared_worker_broadcast_partitioned": true,
      "fpi_cache_storage_opaque_padded": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.00
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

---

## 69. WebGPU Sampler Anisotropy Guard & TLS Key-Update FPI Audit

Added (`MIT OR Apache-2.0`) to report per-profile WebGPU sampler `maxAnisotropy` clamping (`1`..`4`, default `4`), WebGL2 shader precision normalization, Canvas 2D text rendering anchoring, and bundled font optical sizing anchoring across active profiles, and to audit per-profile TLS 1.3 `KeyUpdate` cadence clamping, zeroed QUIC spin bits, first-party-isolated `ServiceWorker` scoping, and padded `IndexedDB` storage buckets. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgpu-sampler-anisotropy-guard`
Returns per-profile WebGPU sampler `maxAnisotropy` clamping, WebGL2 shader precision normalization, Canvas 2D text rendering anchoring, and bundled font optical sizing anchoring guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgpu-sampler-anisotropy-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `webgpu_sampler_anisotropy_clamped` (boolean): `true` when WebGPU sampler `maxAnisotropy` limits are clamped to a standardized profile ceiling rather than exposing raw GPU hardware maxima
    - `webgpu_max_anisotropy_cap` (integer, `uint32`): active clamped `maxAnisotropy` cap for WebGPU samplers (clamped to `1`..`4`, default `4`)
    - `webgl2_shader_precision_normalized` (boolean): `true` when WebGL2 `getShaderPrecisionFormat` range and precision values are normalized to a deterministic profile-level baseline
    - `canvas_text_rendering_anchored` (boolean): `true` when Canvas 2D `textRendering` hints and glyph rasterization settings are anchored to a deterministic profile-level baseline
    - `bundled_font_optical_sizing_anchored` (boolean): `true` when bundled font families anchor CSS `font-optical-sizing` metrics to a deterministic, OS-independent baseline
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGPU sampler anisotropy guard protections
    - `guarded_profiles` (integer): number of active profiles operating with clamped WebGPU sampler `maxAnisotropy`, normalized WebGL2 shader precision, anchored Canvas 2D text rendering, and anchored bundled font optical sizing enabled
    - `guard_pct` (number): percentage of active profiles covered by full WebGPU sampler anisotropy guard protections (`0.00` to `100.00`)
    ```json
    {
      "webgpu_sampler_anisotropy_clamped": true,
      "webgpu_max_anisotropy_cap": 4,
      "webgl2_shader_precision_normalized": true,
      "canvas_text_rendering_anchored": true,
      "bundled_font_optical_sizing_anchored": true,
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.00
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check

### `GET /api/v1/privacy/tls-key-update-fpi-audit`
Returns per-profile TLS 1.3 `KeyUpdate` cadence clamping, zeroed QUIC spin bit, first-party-isolated `ServiceWorker` scoping, and padded `IndexedDB` storage bucket audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/tls-key-update-fpi-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `tls_key_update_cadence_clamped` (boolean): `true` when TLS 1.3 `KeyUpdate` rekeying cadence is clamped to a standardized profile baseline rather than exposing host-specific record-count or timer thresholds
    - `quic_spin_bit_zeroed` (boolean): `true` when the QUIC latency spin bit is forced to `0` on outbound short-header packets to prevent passive on-path RTT observation
    - `fpi_service_worker_scoped` (boolean): `true` when `ServiceWorker` registrations, caches, and lifecycle scopes are strictly partitioned by top-level first-party site under first-party isolation (FPI)
    - `fpi_indexeddb_bucket_padded` (boolean): `true` when `IndexedDB` storage buckets apply deterministic, first-party-isolated quota padding to prevent cross-site storage-size side channels
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for TLS key-update FPI audit protections
    - `audited_profiles` (integer): number of active profiles operating with clamped TLS `KeyUpdate` cadence, zeroed QUIC spin bit, FPI-scoped `ServiceWorker` registrations, and padded `IndexedDB` storage buckets enabled
    - `audit_pct` (number): percentage of active profiles covered by full TLS key-update FPI audit protections (`0.00` to `100.00`)
    ```json
    {
      "tls_key_update_cadence_clamped": true,
      "quic_spin_bit_zeroed": true,
      "fpi_service_worker_scoped": true,
      "fpi_indexeddb_bucket_padded": true,
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.00
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
---

## 70. Canvas Shadow Blur Guard & QUIC Idle FPI Locks Audit

Added (`MIT OR Apache-2.0`) to report per-profile Canvas 2D `shadowBlur` quantization and maximum radius clamping (`0.0`..`64.0` px), WebGPU texture format tier clamping, CSS `font-synthesis` small-caps anchoring, and WebGL2 `drawBuffers` limit anchoring across active profiles, and to audit per-profile QUIC `max_idle_timeout` bucketing, TLS 1.3 `legacy_session_id_echo` zeroing, first-party-isolated Web Locks API isolation, and first-party-isolated File System Access API partitioning. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/canvas-shadow-blur-guard`
Returns per-profile Canvas 2D `shadowBlur` quantization and max-radius clamping (`0.0`..`64.0` px), WebGPU texture format tier clamping, `font-synthesis` small-caps anchoring, and WebGL2 `drawBuffers` anchoring guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/canvas-shadow-blur-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Canvas shadow blur guard protections
    - `guarded_profiles` (integer): number of active profiles where all Canvas shadow blur guard controls are active (`guarded: true`)
    - `guard_pct` (number): percentage of active profiles covered by full Canvas shadow blur guard protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile guard evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `canvas_shadow_blur_quantized` (boolean): `true` when Canvas 2D `shadowBlur` kernel radii are quantized to deterministic profile-level steps to suppress subpixel blur fingerprinting
      - `canvas_shadow_blur_max_px` (number): active maximum Canvas 2D `shadowBlur` radius ceiling in pixels, clamped to `[0.0..64.0]`
      - `webgpu_texture_format_tier_clamped` (boolean): `true` when WebGPU texture format feature tiers are clamped to a standardized profile baseline rather than exposing raw GPU adapter capabilities
      - `font_synthesis_small_caps_anchored` (boolean): `true` when CSS `font-synthesis-small-caps` glyph metrics are anchored to a deterministic, OS-independent baseline
      - `webgl2_draw_buffers_anchored` (boolean): `true` when WebGL2 `MAX_DRAW_BUFFERS` and `MAX_COLOR_ATTACHMENTS` limits are anchored to a standardized profile ceiling
      - `guarded` (boolean): `true` when all four per-profile guard checks pass and `canvas_shadow_blur_max_px` is within `[0.0..64.0]`
    ```json
    {
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "canvas_shadow_blur_quantized": true,
          "canvas_shadow_blur_max_px": 16.0,
          "webgpu_texture_format_tier_clamped": true,
          "font_synthesis_small_caps_anchored": true,
          "webgl2_draw_buffers_anchored": true,
          "guarded": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5

### `GET /api/v1/privacy/quic-idle-fpi-locks-audit`
Returns per-profile QUIC `max_idle_timeout` bucketing, TLS 1.3 `legacy_session_id_echo` zeroing, first-party-isolated Web Locks API isolation, and first-party-isolated File System Access API partitioning audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/quic-idle-fpi-locks-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for QUIC idle FPI locks audit protections
    - `audited_profiles` (integer): number of active profiles where all QUIC idle FPI locks audit controls are active (`audited: true`)
    - `audit_pct` (number): percentage of active profiles covered by full QUIC idle FPI locks audit protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile audit evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `quic_max_idle_timeout_bucketed` (boolean): `true` when the QUIC `max_idle_timeout` transport parameter is quantized to a standardized profile bucket rather than exposing host-specific timeout defaults
      - `tls_session_id_echo_zeroed` (boolean): `true` when TLS 1.3 `legacy_session_id_echo` handling zeroes or suppresses cross-session tracking echoes in compatibility handshakes
      - `fpi_web_locks_isolated` (boolean): `true` when Web Locks API (`navigator.locks`) lock namespaces are strictly isolated by top-level first-party storage key under first-party isolation (FPI)
      - `fpi_fs_access_partitioned` (boolean): `true` when File System Access API (OPFS / Origin Private File System and directory handle permissions) state is partitioned by top-level first-party site under FPI
      - `audited` (boolean): `true` when all four per-profile audit checks pass
    ```json
    {
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "quic_max_idle_timeout_bucketed": true,
          "tls_session_id_echo_zeroed": true,
          "fpi_web_locks_isolated": true,
          "fpi_fs_access_partitioned": true,
          "audited": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5
---

## 71. Element Render Timing Guard & HTTP/3 Priority FPI Audit

Added (`MIT OR Apache-2.0`) to report per-profile Element Timing `renderTime` coarsening and quantization (`0.1`..`100.0` ms), Paint Timing subframe coarsening, `requestAnimationFrame` cadence bucketing, and Event Timing duration quantization across active profiles, and to audit per-profile HTTP/3 `PRIORITY_UPDATE` frame normalization, TLS 1.3 0-RTT early-data disabling, first-party-isolated Service Worker scope isolation, and first-party-isolated `BroadcastChannel` partitioning. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/element-render-timing-guard`
Returns per-profile Element Timing `renderTime` coarsening and quantum bounds (`0.1`..`100.0` ms), Paint Timing subframe coarsening, `requestAnimationFrame` cadence bucketing, and Event Timing duration quantization guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/element-render-timing-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Element Render Timing guard protections
    - `guarded_profiles` (integer): number of active profiles where all Element Render Timing guard controls are active (`guarded: true`)
    - `guard_pct` (number): percentage of active profiles covered by full Element Render Timing guard protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile guard evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `element_render_time_coarsened` (boolean): `true` when `PerformanceElementTiming.renderTime` timestamps are coarsened to suppress high-resolution paint and compositor timing side channels
      - `element_render_time_quantum_ms` (number): active Element Timing `renderTime` quantization step in milliseconds, clamped to `[0.1..100.0]`
      - `paint_timing_subframe_coarsened` (boolean): `true` when cross-origin and subframe `PerformancePaintTiming` entries are coarsened to prevent subframe rendering timing inference
      - `raf_cadence_bucketed` (boolean): `true` when `requestAnimationFrame` callback timestamps and cadence are bucketed to a standardized display-refresh tier
      - `event_timing_duration_quantized` (boolean): `true` when `PerformanceEventTiming` duration measurements are quantized to suppress input-latency fingerprinting
      - `guarded` (boolean): `true` when all four per-profile guard checks pass and `element_render_time_quantum_ms` is within `[0.1..100.0]`
    ```json
    {
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "element_render_time_coarsened": true,
          "element_render_time_quantum_ms": 4.0,
          "paint_timing_subframe_coarsened": true,
          "raf_cadence_bucketed": true,
          "event_timing_duration_quantized": true,
          "guarded": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5

### `GET /api/v1/privacy/http3-priority-fpi-audit`
Returns per-profile HTTP/3 `PRIORITY_UPDATE` frame normalization, TLS 1.3 0-RTT early-data disabling, first-party-isolated Service Worker scope isolation, and first-party-isolated `BroadcastChannel` partitioning audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/http3-priority-fpi-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for HTTP/3 priority and FPI audit protections
    - `audited_profiles` (integer): number of active profiles where all HTTP/3 priority and FPI audit controls are active (`audited: true`)
    - `audit_pct` (number): percentage of active profiles covered by full HTTP/3 priority and FPI audit protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile audit evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `http3_priority_update_normalized` (boolean): `true` when HTTP/3 `PRIORITY_UPDATE` urgency and incremental flags are normalized to a canonical profile schedule
      - `tls_early_data_zero_rtt_disabled` (boolean): `true` when TLS 1.3 0-RTT early data is disabled to prevent replay and cross-session resumption linkability
      - `fpi_service_worker_scope_isolated` (boolean): `true` when Service Worker registrations and scopes are strictly isolated by top-level first-party site under first-party isolation (FPI)
      - `fpi_broadcast_channel_partitioned` (boolean): `true` when `BroadcastChannel` messaging namespaces are partitioned by top-level first-party storage key under FPI
      - `audited` (boolean): `true` when all four per-profile audit checks pass
    ```json
    {
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "http3_priority_update_normalized": true,
          "tls_early_data_zero_rtt_disabled": true,
          "fpi_service_worker_scope_isolated": true,
          "fpi_broadcast_channel_partitioned": true,
          "audited": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5
---

## 72. WebGL2 Uniform Block Guard & Wasm Multi-Memory FPI Audit

Added (`MIT OR Apache-2.0`) to report per-profile WebGL2 `MAX_UNIFORM_BLOCK_SIZE` bounds (`16384`..`65536` bytes, 16-byte aligned), WebGPU compute workgroup invocation clamping, `ImageBitmap` color-space anchoring, and CSS `font-stretch` family anchoring across active profiles, and to audit per-profile WebAssembly multi-memory count limits (`1`..`4`), TLS ALPS codepoint ordering anchoring, first-party-isolated `SharedWorker` origin isolation, and first-party-isolated Speculation Rules partitioning. Both endpoints are served strictly over the `127.0.0.1` loopback interface, return `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, and `Connection: close`, and enforce `prismd`'s anti-DNS-rebinding `Host` guard (`403 Forbidden`) and anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`) as defined in Section 1.

### `GET /api/v1/privacy/webgl2-uniform-block-guard`
Returns per-profile WebGL2 `MAX_UNIFORM_BLOCK_SIZE` byte caps (`16384`..`65536`, 16-byte aligned), WebGPU compute workgroup invocation clamping, Canvas `ImageBitmap` color-space anchoring, and CSS `font-stretch` family anchoring guard metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/webgl2-uniform-block-guard
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for WebGL2 Uniform Block guard protections
    - `guarded_profiles` (integer): number of active profiles where all WebGL2 Uniform Block guard controls are active (`guarded: true`)
    - `guard_pct` (number): percentage of active profiles covered by full WebGL2 Uniform Block guard protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile guard evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `webgl2_max_uniform_block_size_bytes` (integer): active WebGL2 `MAX_UNIFORM_BLOCK_SIZE` cap in bytes, clamped to `[16384..65536]` and 16-byte aligned (`webgl2_max_uniform_block_size_bytes % 16 == 0`)
      - `webgpu_compute_workgroup_invocations_clamped` (boolean): `true` when WebGPU `maxComputeInvocationsPerWorkgroup` is clamped to a standardized profile tier to suppress GPU hardware fingerprinting
      - `canvas_image_bitmap_color_space_anchored` (boolean): `true` when `createImageBitmap` and Canvas 2D color-space conversion pipelines are anchored to a canonical profile color space
      - `font_stretch_family_anchored` (boolean): `true` when CSS `font-stretch` and font-family metric resolution are anchored to the profile's OS-coherent font inventory
      - `guarded` (boolean): `true` when `webgl2_max_uniform_block_size_bytes` is within `[16384..65536]` and 16-byte aligned and all three boolean guard checks pass
    ```json
    {
      "total_profiles": 1,
      "guarded_profiles": 1,
      "guard_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "webgl2_max_uniform_block_size_bytes": 16384,
          "webgpu_compute_workgroup_invocations_clamped": true,
          "canvas_image_bitmap_color_space_anchored": true,
          "font_stretch_family_anchored": true,
          "guarded": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5

### `GET /api/v1/privacy/wasm-multi-memory-fpi-audit`
Returns per-profile WebAssembly multi-memory count limits (`1`..`4`), TLS ALPS codepoint ordering anchoring, first-party-isolated `SharedWorker` origin isolation, and first-party-isolated Speculation Rules partitioning audit metrics across the daemon and all active profiles.

- **Security Perimeter:** Loopback-only (`127.0.0.1`), anti-DNS-rebinding `Host` guard (`403 Forbidden`), anti-CSRF `Sec-Fetch-Site: cross-site` guard (`403 Forbidden`)
- **Security & Response Headers:** `Content-Type: application/json; charset=utf-8`, `X-Prism-Daemon: prismd-cpp20`, `Connection: close`
- **Request Body:** None
- **Example (`curl`):**
  ```bash
  curl -sS -H "Host: 127.0.0.1:17777" http://127.0.0.1:17777/api/v1/privacy/wasm-multi-memory-fpi-audit
  ```
- **Responses:**
  - **`200 OK`**
    - `total_profiles` (integer): total number of active (non-deleted) profiles evaluated for Wasm multi-memory and FPI audit protections
    - `audited_profiles` (integer): number of active profiles where all Wasm multi-memory and FPI audit controls are active (`audited: true`)
    - `audit_pct` (number): percentage of active profiles covered by full Wasm multi-memory and FPI audit protections (`0.00` to `100.00`)
    - `profiles` (array of objects): per-profile audit evaluation entries, each containing:
      - `profile_id` (string): unique profile identifier
      - `name` (string): human-readable profile name
      - `os_family` (string): target operating system family configured for the profile (e.g., `"windows"`, `"macos"`, `"linux"`)
      - `wasm_multi_memory_max_count` (integer): maximum number of linear memories permitted per WebAssembly module under the multi-memory proposal, clamped to `[1..4]`
      - `tls_alps_codepoint_order_anchored` (boolean): `true` when TLS ALPS (Application-Layer Protocol Settings) extension codepoint selection and ordering are anchored to a canonical profile schedule
      - `fpi_shared_worker_origin_isolated` (boolean): `true` when `SharedWorker` instances are strictly isolated by top-level first-party site under first-party isolation (FPI)
      - `fpi_speculation_rules_partitioned` (boolean): `true` when Speculation Rules prefetch and prerender caches are partitioned by top-level first-party storage key under FPI
      - `audited` (boolean): `true` when `wasm_multi_memory_max_count` is within `[1..4]` and all three boolean audit checks pass
    ```json
    {
      "total_profiles": 1,
      "audited_profiles": 1,
      "audit_pct": 100.00,
      "profiles": [
        {
          "profile_id": "prof-001",
          "name": "Primary Profile",
          "os_family": "linux",
          "wasm_multi_memory_max_count": 2,
          "tls_alps_codepoint_order_anchored": true,
          "fpi_shared_worker_origin_isolated": true,
          "fpi_speculation_rules_partitioned": true,
          "audited": true
        }
      ]
    }
    ```
  - **`403 Forbidden`**: returned if the request fails the anti-DNS-rebinding `Host` check or the anti-CSRF `Sec-Fetch-Site: cross-site` check
  - **`404 Not Found`**: returned for unsupported HTTP methods (non-`GET` requests) on this route (`{"error":"Endpoint not found"}`), per Section 1.5
