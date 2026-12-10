<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser Mobile Architecture (`v0.1.0-alpha.10`)

License: `MIT OR Apache-2.0`

Prism Browser's mobile tier under `app/android/` and `app/ios/` enforces strict **platform honesty**. Android supports isolated per-profile containers, foreground `VpnService` proxy routing, and custom native C++20-patched Chromium/GeckoView builds. iOS—governed by Apple's platform WebKit requirement—operates strictly as an **honest Profile, Vault, and Encrypted Sync Companion** rather than a simulated third-party C++ browser engine.

Both mobile clients talk to the native C++20 `prismd` local control plane (`daemon/src/http_server.cc`, default `http://127.0.0.1:17777`) over a loopback-only HTTP/1.1 JSON contract, including the `v0.1.0-alpha.10` telemetry, RFC 6238 TOTP vault, SHA-256 profile snapshot, tamper-evident audit verification, and TCP proxy probe endpoints.

## 1. Platform Capability Matrix

| Capability | Android (`app/android/`) | iOS Companion (`app/ios/`) |
| :--- | :--- | :--- |
| **Role** | Native container/VPN isolation + custom Chromium/GeckoView + `prismd` companion | Honest Profile, Vault, and Encrypted Sync Companion |
| **Custom C++20 Browser Engine** | Supported (custom patched Chromium / GeckoView targets) | Not supported on standard iOS (Apple App Store Review Guidelines 2.5.6 require WebKit) |
| **JavaScript Fingerprint Injection** | Strictly forbidden (`js_injection: false`) | Strictly forbidden (`js_injection: false`) |
| **Network Isolation Bridge** | `PrismVpnService` (`android.net.VpnService` + API 29+ `ProxyInfo`) via `PrismVpnBridge.kt` | `NEProxySettings` + iOS 17+ `WKWebsiteDataStore.proxyConfigurations` via `PrismNetworkBridge.swift` |
| **Storage Container Isolation** | `WebView.setDataDirectorySuffix` (API 28+) + AndroidX `ProfileStore` (`MULTI_PROFILE`) | `WKWebsiteDataStore.nonPersistent()` + iOS 17+ deterministic `WKWebsiteDataStore(forIdentifier:)` |
| **Flutter MethodChannel** | `org.prismbrowser.studio/native` | `org.prismbrowser.studio/native` |
| **`prismd` Companion HTTP Client** | `PrismDaemonCompanionClient.kt` (`java.net.HttpURLConnection`, zero third-party deps) | `PrismDaemonCompanionClient.swift` (`Foundation.URLSession`, zero third-party deps) |
| **Encrypted Profile Sync** | AES-256-GCM + PBKDF2-HMAC-SHA256 (`200000` iterations) via `prismd` | AES-256-GCM + PBKDF2-HMAC-SHA256 (`200000` iterations) via `prismd` |
| **`v0.1.0-alpha.10` Companion APIs** | Runtime stats, RFC 6238 TOTP, SHA-256 snapshots, audit chain verification, TCP proxy pre-flight probes | Runtime stats (read-only), RFC 6238 TOTP vault, SHA-256 snapshots, audit chain verification, TCP proxy pre-flight probes |

## 2. Android Architecture (`app/android/`)

Android provides both native per-profile OS isolation and a clean-room companion bridge to the C++20 `prismd` control plane.

### 2.1 Native Isolation & VPN Bridge (`PrismVpnBridge.kt`)

`PrismMainActivity` registers `PrismVpnBridge` on the Flutter `MethodChannel` `org.prismbrowser.studio/native` and applies any initial profile storage suffix before WebView initialization:

- **Per-Profile VPN Tunnel (`PrismVpnService`)**: Extends `android.net.VpnService` with `FOREGROUND_SERVICE_SPECIAL_USE`, establishing an isolated `10.214.0.2/32` TUN interface with configurable MTU (`1280..9000`), custom DNS resolvers, bypass host lists, and direct HTTP proxy attachment (`ProxyInfo.buildDirectProxy`) on Android 10+ (API 29+).
- **Storage Isolation (`PrismWebViewIsolation`)**: Sanitizes profile IDs into deterministic `prism_profile_<id>` suffixes, applies `WebView.setDataDirectorySuffix` (API 28+), manages AndroidX `ProfileStore` multi-profile stores when `WebViewFeature.MULTI_PROFILE` is available, and supports full per-profile cookie/storage/directory purge.
- **Custom Native Engine Path**: Android allows shipping custom native C++20-patched Chromium/GeckoView binaries that consume canonical `--prism-profile=<path/to/prism_profile.json>` bundles without JavaScript shims.

### 2.2 `prismd` Companion Client (`PrismDaemonCompanionClient.kt`)

Located at `app/android/app/src/main/kotlin/org/prismbrowser/studio/PrismDaemonCompanionClient.kt`:

- **Zero External Dependencies**: Built strictly with the Kotlin standard library, `java.net.HttpURLConnection`, and Android's built-in `org.json` parser (`JSONObject`, `JSONArray`).
- **Loopback Perimeter & Safety Controls**: Validates loopback-only base URLs (`127.0.0.1`, `localhost`, `[::1]`) at construction, disables HTTP redirects (`instanceFollowRedirects = false`), disables HTTP caching (`useCaches = false`), enforces bounded UTF-8 response reads (`DEFAULT_MAX_RESPONSE_BYTES = 16 MiB`, configurable `1 KiB..64 MiB`), and raises structured `PrismDaemonException(statusCode, endpoint, daemonError, message)` errors for non-2xx responses or malformed JSON.
- **Local Transport**: Connects to an on-device `prismd` bound to `127.0.0.1:17777`, or to a workstation `prismd` over USB loopback forwarding (`adb reverse tcp:17777 tcp:17777`).
- **Core Request Pipeline**: All endpoint wrappers route through `requestJson(method: String, path: String, body: JSONObject?)`, which attaches `Accept: application/json`, `Content-Type: application/json; charset=utf-8` (for request bodies), and `X-Prism-Client`, using fixed-length streaming (`setFixedLengthStreamingMode`) to stay cleanly within `prismd`'s `512 KiB` request payload cap.

## 3. iOS Companion Architecture (`app/ios/`)

### 3.1 Explicit Apple WebKit Restriction & Honest Scope

Apple's iOS platform policy (App Store Review Guidelines 2.5.6) mandates that standard iOS applications render web content using Apple's system WebKit framework (`WKWebView`). Third-party C++20 Blink/Chromium or Gecko rendering engines cannot be shipped in general-distribution iOS builds.

Prism Browser treats this constraint as a hard architectural truth:

1. **No Fake Chromium/Gecko Claims**: The iOS app never claims to execute Prism's C++20 Chromium or Gecko patches, and exposes `PrismIOSCompanionCapabilities.current` (`platform == "ios"`, `role == "profile-vault-sync-companion"`, `webkitRestrictedPlatform == true`, `customCppBrowserEngineSupported == false`, `jsFingerprintInjection == false`, `supportsEncryptedProfileSync == true`, `supportsLoopbackDaemonBridge == true`).
2. **No JavaScript Spoofing Workarounds**: Prism Browser forbids injecting JavaScript fingerprint overrides into `WKWebView` to simulate native C++ browser behavior.
3. **Honest Companion Responsibilities**: iOS serves as a first-class **Profile, Vault, and Encrypted Sync Companion**—allowing users to verify `prismd` health and runtime telemetry, generate local RFC 6238 TOTP codes, inspect and organize profiles, create and verify SHA-256 profile snapshots, validate the tamper-evident SHA-256 audit ledger, pre-flight probe upstream proxy endpoints, audit real-device hardware captures, export/import AES-256-GCM encrypted profile bundles, and open isolated WebKit companion containers when needed.

### 3.2 Native Container & Proxy Bridge (`PrismNetworkBridge.swift`)

Registered in `AppDelegate.swift` on `MethodChannel` `org.prismbrowser.studio/native`:

- Creates isolated `WKWebsiteDataStore` instances (`WKWebsiteDataStore.nonPersistent()` for ephemeral sessions, or deterministic UUID `WKWebsiteDataStore(forIdentifier:)` on iOS 17+).
- Configures `NEProxySettings` (excluding `127.0.0.1`, `localhost`, `::1`) and binds iOS 17+ `ProxyConfiguration` (`socksv5Proxy` / `httpCONNECTProxy`) directly to each profile's `WKWebsiteDataStore`.
- Supports complete per-profile website data purge via `removeData(ofTypes: WKWebsiteDataStore.allWebsiteDataTypes(), modifiedSince: .distantPast)`.

### 3.3 `prismd` Companion Client (`PrismDaemonCompanionClient.swift`)

Located at `app/ios/Runner/PrismDaemonCompanionClient.swift`:

- **Zero External Dependencies**: Built strictly with Apple `Foundation` (`URLSession`, `JSONDecoder`, `JSONEncoder`) using Swift `async/await` and `Sendable` `Codable` value types.
- **Ephemeral, No-Redirect Transport**: Uses `URLSessionConfiguration.ephemeral` with `httpShouldSetCookies = false`, `httpCookieAcceptPolicy = .never`, `urlCache = nil`, `requestCachePolicy = .reloadIgnoringLocalCacheData`, and a dedicated `LoopbackRedirectBlocker` (`URLSessionTaskDelegate`) so requests and sensitive payloads (passphrases, TOTP secrets) cannot be cached on disk or redirected off the loopback perimeter.
- **Core Request Pipeline**: All endpoint wrappers route through the generic `sendRequest<RequestBody: Encodable, ResponseBody: Decodable>(method:path:body:)`, validating `URLComponents` against `["127.0.0.1", "localhost", "::1"]`, capping responses at `defaultMaxResponseBytes` (`16 MiB`), and surfacing structured `PrismDaemonCompanionError` cases (`.httpError(statusCode:endpoint:daemonMessage:)`, `.decodingError`, `.nonLoopbackHostRefused`, `.responseTooLarge`).
- **ATS Configuration**: Pairs with `NSAppTransportSecurity` -> `NSAllowsLocalNetworking = true` in `app/ios/Runner/Info.plist` for local loopback companion communication.

## 4. `prismd` Companion HTTP API Contract (`v0.1.0-alpha.10`)

Both `PrismDaemonCompanionClient.kt` and `PrismDaemonCompanionClient.swift` target the same C++20 `prismd` HTTP/1.1 endpoints (`daemon/src/http_server.cc`, default `http://127.0.0.1:17777`).

### 4.1 Core Baseline Endpoints

| Method | Endpoint | Purpose | Key JSON Fields |
| :--- | :--- | :--- | :--- |
| `GET` | `/api/v1/health` | Daemon liveness & invariant check | `status`, `daemon`, `version`, `engine_version`, `cpp20_modules`, `native_cpp_only`, `js_injection`, `python_runtime_required`, `active_relays`, `running_profiles`, `stored_captures` |
| `GET` | `/api/v1/profiles` | List persisted browser profiles | `count`, `profiles[]` (`id`, `name`, `anchor_id`, `engine_flavor`, `created_at`) |
| `POST` | `/api/v1/profiles` | Create a profile bound to an anchor | Request: `name`, `anchor_id`, `engine_flavor`; Response (`201`): profile summary |
| `GET` | `/api/v1/captures` | List verified real-device captures | `count`, `captures[]` (`capture_id`, `os_family`, `gpu_renderer`, `sha256`) |
| `POST` | `/api/v1/profiles/export-encrypted` | Export E2EE profile sync bundle | Request: `passphrase`; Response (`200`): `alg` (`AES-256-GCM`), `kdf` (`PBKDF2-HMAC-SHA256`), `iterations` (`200000`), `profile_count`, `salt_hex`, `iv_hex`, `tag_hex`, `ciphertext_hex` |
| `POST` | `/api/v1/profiles/import-encrypted` | Import E2EE profile sync bundle | Request: envelope fields + `passphrase`; Response (`200`): `imported`, `imported_count` (or `401` on authentication failure) |

### 4.2 `v0.1.0-alpha.10` Endpoint Extensions

| Method | Endpoint | Success / Error Status | Request JSON | Response JSON Fields |
| :--- | :--- | :--- | :--- | :--- |
| `GET` | `/api/v1/stats` | `200 OK` | None | `profiles_total`, `chromium_profiles`, `gecko_profiles`, `registered_engines`, `active_relays`, `running_processes`, `stored_captures`, `audit_chain_valid` |
| `POST` | `/api/v1/vault/totp` | `200 OK` / `400 Bad Request` | `secret` (Base32-encoded RFC 6238 secret) | `code`, `remaining_seconds` |
| `POST` | `/api/v1/profiles/<id>/snapshots` | `201 Created` / `404 Not Found` / `500 Internal Server Error` | `label` (human-readable checkpoint label) | `snapshot_id`, `profile_id`, `label`, `sha256`, `verified` |
| `GET` | `/api/v1/profiles/<id>/snapshots` | `200 OK` | None | `count`, `snapshots[]` (`snapshot_id`, `label`, `sha256`, `verified`) |
| `GET` | `/api/v1/audit-logs/verify` | `200 OK` (valid) / `409 Conflict` (broken chain) | None | `chain_valid`, `platform` |
| `POST` | `/api/v1/proxies/probe` | `200 OK` / `400 Bad Request` | `host`, `port` (`1..65535`), `timeout_ms` (optional, default `2000`) | `reachable`, `latency_ms`, `error` |

## 5. Mobile Integration Patterns for `v0.1.0-alpha.10` Endpoints

Each `v0.1.0-alpha.10` endpoint maps cleanly onto the existing zero-dependency HTTP pipeline in both `PrismDaemonCompanionClient.kt` and `PrismDaemonCompanionClient.swift`, while preserving platform honesty between Android's full native-container/engine capabilities and iOS's Profile/Vault/Sync Companion role.

### 5.1 Daemon Runtime Telemetry (`GET /api/v1/stats`)

Backed by `ComputeDaemonStats(...)` in `daemon/src/daemon_stats.h`, this endpoint aggregates live profile flavor counts, registered engine binaries, active proxy relays, running browser processes, stored captures, and audit chain integrity in a single round-trip.

- **Android (`PrismDaemonCompanionClient.kt`)**: Calls `requestJson("GET", "/api/v1/stats", null)` and decodes the 8 fields into an immutable Kotlin `data class` (`DaemonStats`) for the Studio control dashboard, verifying `registered_engines > 0` and `audit_chain_valid == true` before launching native Chromium/GeckoView profiles.
- **iOS (`PrismDaemonCompanionClient.swift`)**: Calls `sendRequest(method: "GET", path: "/api/v1/stats", body: Optional<Int>.none)` into a `Sendable` `Codable` struct (`PrismDaemonStats`). Under Apple's WebKit rule, `chromium_profiles`, `gecko_profiles`, `registered_engines`, and `running_processes` are presented strictly as **companion telemetry** reflecting the connected `prismd` host—never as local iOS C++ browser processes.

### 5.2 Local RFC 6238 TOTP Vault (`POST /api/v1/vault/totp`)

Generates a standard 6-digit RFC 6238 TOTP code and time-step countdown (`remaining_seconds`) directly inside `prismd`'s native C++20 OpenSSL/HMAC engine (`daemon/src/totp_rfc6238.cc`).

- **Android (`PrismDaemonCompanionClient.kt`)**: Validates that `secret.trim()` is non-empty, submits `{"secret": ...}` via `requestJson("POST", "/api/v1/vault/totp", payload)`, and parses `code` and `remaining_seconds`. Invalid Base32 input surfaces as `PrismDaemonException(statusCode = 400)` with `prismd`'s validation message. Because `useCaches = false` and loopback-only routing are enforced, raw Base32 secrets never leave the loopback perimeter.
- **iOS (`PrismDaemonCompanionClient.swift`)**: First-class Vault Companion capability. Submits an `Encodable` `{"secret": ...}` payload through `URLSessionConfiguration.ephemeral` (zero disk cache, zero cookie persistence, redirects blocked via `LoopbackRedirectBlocker`) and decodes `code` + `remaining_seconds` to drive the companion 2FA countdown UI. Callers should avoid logging request payloads and clear secret strings from transient UI state after use.

### 5.3 SHA-256 Profile Snapshots (`POST` & `GET /api/v1/profiles/<id>/snapshots`)

Creates tamper-evident, SHA-256-verified profile snapshots (`POST`, returning `201 Created` and appending a `profile.snapshot` audit ledger entry) and lists existing snapshots with live SHA-256 verification (`GET`, returning `200 OK`).

- **Android (`PrismDaemonCompanionClient.kt`)**:
  - Sanitizes/validates `<id>` (non-blank, no path-traversal `/` characters) before constructing `/api/v1/profiles/<id>/snapshots`.
  - Uses `POST` with `{"label": ...}` to checkpoint profile state prior to native engine launches or storage migrations, and `GET` to audit `verified == true` and display SHA-256 digests.
  - Maps `404 Not Found` (`Profile not found`) and `500 Internal Server Error` (`Failed to create snapshot`) to structured `PrismDaemonException` instances.
- **iOS (`PrismDaemonCompanionClient.swift`)**:
  - Uses `POST` and `GET` on `/api/v1/profiles/<id>/snapshots` as part of the Profile & Encrypted Sync Companion lifecycle—for example, taking a verified checkpoint before importing an AES-256-GCM sync bundle (`/api/v1/profiles/import-encrypted`) and auditing `verified` status across synced profiles without requiring a local C++ browser binary.
  - Validates `<id>` before assigning `URLComponents.path` and decodes `snapshot_id`, `profile_id` (on `POST`), `label`, `sha256`, and `verified` via `Codable` `CodingKeys`.

### 5.4 Tamper-Evident Audit Ledger Verification (`GET /api/v1/audit-logs/verify`)

Verifies the complete SHA-256 hash chain in `prismd`'s audit ledger (`daemon/src/audit_ledger.cc`). Crucially, `prismd` signals a broken or tampered chain using an HTTP **`409 Conflict`** status with a valid JSON body (`{"chain_valid": false, "platform": "<platform>"}`) rather than `200 OK`.

- **Android (`PrismDaemonCompanionClient.kt`)**: Because `requestJson` throws `PrismDaemonException` for any status outside `200..299`, the `/api/v1/audit-logs/verify` wrapper explicitly handles `statusCode == 409`—either reading the `409` JSON body directly or catching `PrismDaemonException` with `statusCode == 409`—and returns a structured `AuditChainVerification(chainValid = false, platform = ...)` result instead of a generic network failure. When `chainValid == false`, the Android Studio UI fails closed and blocks unverified launches/syncs until resolved.
- **iOS (`PrismDaemonCompanionClient.swift`)**: Likewise, because `sendRequest` throws `PrismDaemonCompanionError.httpError(statusCode: 409, ...)` on non-2xx responses, the iOS companion explicitly decodes `409 Conflict` responses for `/api/v1/audit-logs/verify` into `PrismAuditChainVerification(chainValid: false, platform: ...)` (preserving `platform` telemetry) and presents a fail-closed integrity warning before allowing encrypted sync exports or imports.

### 5.5 Non-Blocking TCP Proxy Pre-Flight Probe (`POST /api/v1/proxies/probe`)

Backed by `ProbeTcpEndpoint(host, port, timeout_ms)` in `daemon/src/proxy_probe.{h,cc}`, `prismd` performs a native C++20 non-blocking POSIX TCP `connect()` + `poll()` reachability and latency check (`default timeout_ms = 2000`) and returns `{"reachable": bool, "latency_ms": number, "error": string}`.

- **Android (`PrismDaemonCompanionClient.kt`)**: Invokes `POST /api/v1/proxies/probe` with `{"host": ..., "port": ..., "timeout_ms": ...}` before starting a `prismd` loopback relay (`/api/v1/proxies/start`) or applying `ProxyInfo.buildDirectProxy` inside `PrismVpnService`. Because `readTimeoutMs` (`10_000 ms` default) exceeds `prismd`'s default `2000 ms` probe timeout, callers passing a custom `timeout_ms` should keep it strictly below `readTimeoutMs` so the daemon's structured `reachable: false` + `error` payload returns cleanly instead of triggering a client socket timeout.
- **iOS (`PrismDaemonCompanionClient.swift`)**: Invokes `POST /api/v1/proxies/probe` before binding `NEProxySettings` or iOS 17+ `WKWebsiteDataStore.proxyConfigurations` in `PrismNetworkBridge.swift` for isolated companion WebKit sessions. Offloading TCP reachability probing to `prismd` gives consistent latency diagnostics (`latency_ms`) and error strings (`error`) across desktop, Android, and iOS while keeping upstream proxy credentials out of probe payloads.

## 6. Security & Clean-Room Invariants

- **Strict Loopback Perimeter**: `prismd` binds exclusively to `127.0.0.1`, blocks non-loopback `Host` headers (`403 Forbidden`, anti-DNS-rebinding), and rejects `Sec-Fetch-Site: cross-site` (`403 Forbidden`, anti-CSRF). Both `PrismDaemonCompanionClient.kt` and `PrismDaemonCompanionClient.swift` independently validate loopback hosts (`127.0.0.1`, `localhost`, `[::1]`) before opening a socket, disable HTTP caching, cap response sizes at `16 MiB` by default, and refuse all HTTP redirects.
- **Zero-Knowledge Encrypted Sync & Local Secrets**: Passphrases and RFC 6238 TOTP Base32 secrets are transmitted only over the local loopback channel to `prismd` for local OpenSSL AES-256-GCM / HMAC-SHA1 processing; encrypted sync envelopes (`salt_hex`, `iv_hex`, `tag_hex`, `ciphertext_hex`) are opaque outside the device and fail closed (`401 Unauthorized`) on wrong passphrases or tampered GCM authentication tags.
- **Tamper-Evident Fail-Closed Integrity**: Both mobile clients treat `409 Conflict` (`chain_valid: false`) from `/api/v1/audit-logs/verify` and `verified: false` from `/api/v1/profiles/<id>/snapshots` as explicit security alerts rather than silent warnings.
- **Clean-Room Licensing**: All Android Kotlin, iOS Swift, C++20 daemon, and documentation artifacts are original clean-room implementations dual-licensed under `MIT OR Apache-2.0` with zero copyleft dependencies and zero proprietary DRM components.
