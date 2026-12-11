<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser Troubleshooting Guide (`v0.1.0-alpha.88`)

> **Status (2026-12-11):** Some sections below still describe the retired Python prototype (`prism.py`, `prism_app/`, `scripts/`). The current architecture is Flutter (`app/`) + native `prismd` (`daemon/`) + `engine/`. For current build and run commands, use [`BUILD_GUIDE.md`](./BUILD_GUIDE.md). The engine-registration steps below use the native loopback API.

> **License**: Dual-licensed under **MIT OR Apache-2.0**. Prism Browser enforces native C++20 isolation with zero JavaScript injection and zero proprietary media-protection blobs.

This guide covers real operational issues encountered when running the local Control Plane, building and registering native patched engines, rebuilding the C++20 FFI shared library, and operating the Android container and iOS Companion bridges.

---

## 1. `EngineNotInstalledError` (Building & Registering Patched Chromium / Gecko)

### Symptom

Launching a profile fails with `EngineNotInstalledError`:

```text
No verified Prism-patched 'chromium' native engine binary is registered.
Prism refuses to fake anti-detect on stock unpatched browsers.
```

### Why This Happens

Prism Browser never falls back to stock unpatched Chrome or Firefox. The native `EngineRegistry` in `prismd` (`daemon/src/profile_store.cc`) requires a SHA-256-verified Prism-patched binary registered under `<data-dir>/engines/<engine>/<version>/prism_engine_manifest.json` with all `35` C++20 anti-detect modules (`prism_engine_module_count() == 35`).

Supported milestones:

- **Chromium**: `M159` (applyable native C++ series in `engine/chromium_patches/series.txt`, pinned to `159.0.8131.1`)
- **Gecko**: `159` (applyable native C++ series in `engine/gecko_patches/series`, pinned to `FIREFOX_159_0_RELEASE`)

### Resolution

#### Step 1: Build a Native Patched Engine

**Chromium (`M159`)** — requires a Chromium `src/` checkout with `depot_tools` (`gn`, `autoninja`); `engine/build/Dockerfile.chromium-builder` is a validation wrapper that expects the checkout mounted at `/workspace/chromium/src`:

```bash
# 1. Dry-run validation of overlay, patch series, and GN args
python3 engine/build/build_prism_chromium.py \
  --chromium-src /path/to/chromium/src \
  --target linux-x64 \
  --dry-run

# 2. Full build (targets: linux-x64, macos-arm64, windows-x64)
python3 engine/build/build_prism_chromium.py \
  --chromium-src /path/to/chromium/src \
  --target linux-x64 \
  --out-dir PrismRelease
```

**Gecko (`159`)** — requires a Firefox `mozilla-central` checkout with `./mach`:

```bash
# 1. Dry-run validation of overlay, patch series, and mozconfig
python3 engine/build/build_prism_gecko.py \
  --gecko-src /path/to/mozilla-central \
  --target linux-x64 \
  --dry-run

# 2. Full build (targets: linux-x64, macos-arm64, windows-x64)
python3 engine/build/build_prism_gecko.py \
  --gecko-src /path/to/mozilla-central \
  --target linux-x64
```

#### Step 2: Register & SHA-256 Verify through `prismd`

Start `prismd`, then register the compiled binary. The native `EngineRegistry` computes the SHA-256 digest, writes `prism_engine_manifest.json`, and verifies integrity:

```bash
./daemon/prismd --host 127.0.0.1 --port 17777 --data-dir ./prismd-data

# Register patched Chromium M159
curl -sS -X POST http://127.0.0.1:17777/api/v1/engines/register \
  -H 'Content-Type: application/json' \
  -d '{"engine":"chromium","version":"M159","binary_path":"/path/to/chromium/src/out/PrismRelease/chrome"}'

# Register patched Gecko 159
curl -sS -X POST http://127.0.0.1:17777/api/v1/engines/register \
  -H 'Content-Type: application/json' \
  -d '{"engine":"gecko","version":"159","binary_path":"/path/to/mozilla-central/obj-prism-linux-x64/dist/bin/firefox"}'

# Verify every registered engine
curl -sS http://127.0.0.1:17777/api/v1/engines/verify-all
```

Engines are stored under `<data-dir>/engines`; the module count is derived from the compiled overlay (`35`) and cannot be overridden from the request.

### Common `EngineIntegrityError` Causes

| Error Code | Cause | Fix |
| --- | --- | --- |
| `binary_missing_or_not_executable` | Binary was moved/deleted or lacks execute bits. | Restore the binary path or run `chmod +x /path/to/binary` (Linux/macOS), then re-register. |
| `sha256_mismatch` | Binary was recompiled or modified after registration. | Re-register through `POST /api/v1/engines/register` to refresh the manifest SHA-256 digest. |
| `cpp_module_count_mismatch` | Registered manifest does not declare all `35` C++20 modules. | Rebuild with the complete `engine/src_overlay/prism/` tree and re-register. |
| `manifest_missing` | `prism_engine_manifest.json` was removed from `<data-dir>/engines/<engine>/<version>/`. | Re-register through `POST /api/v1/engines/register`. |

---

## 2. Loopback Port `17777` Conflicts

### Symptom

Another process is already bound to `127.0.0.1:17777`, causing `prism.py server` to select a higher port automatically or causing external clients (Flutter Studio, MCP clients) to fail when targeting `17777`.

### Behavior

- By default, `PrismServer` binds strictly to `127.0.0.1:17777` (`DEFAULT_HOST = "127.0.0.1"`, `DEFAULT_PORT = 17777` in `prism_app/__init__.py`).
- `prism.py` (`_pick_port`) probes `17777` through `17816` (`40` consecutive ports) and falls back to an OS-assigned ephemeral port if all `40` are occupied. Check the printed `Studio URL` line on startup to see the actual bound port.

### Diagnosis

Identify which process holds port `17777`:

```bash
# Linux
ss -tlnp | grep 17777

# macOS / Linux (lsof)
lsof -iTCP:17777 -sTCP:LISTEN
```

```bat
REM Windows (Command Prompt / PowerShell)
netstat -ano | findstr :17777
```

### Resolution

- Stop the stale Prism daemon or conflicting local service, **or**
- Start Prism on an explicit free loopback port:

```bash
# Direct CLI
python3 prism.py server --host 127.0.0.1 --port 17780

# Via launcher script (forwards flags to `prism.py server`)
./start.sh --port 17780
```

```bat
REM Windows launcher
start.bat --port 17780
```

> **Security Perimeter Note**: `PrismServer` intentionally rejects non-loopback `Host` headers (HTTP `403`, DNS-rebinding protection) and `Sec-Fetch-Site: cross-site` requests (HTTP `403`, CSRF protection). Keep `--host 127.0.0.1` and do not expose the control plane directly on `0.0.0.0`.

---

## 3. `libprism_engine.so` Rebuilds & C++20 FFI Errors

### Symptom

`python3 prism.py doctor` reports:

```json
"libprism_engine": {
  "status": "NOT_BUILT",
  "error": "...",
  "module_count": 0
}
```

Or loading `PrismNativeEngine` fails with `OSError` / missing symbol errors after pulling C++ source updates or switching architectures.

### Why This Happens

`prism.py doctor` instantiates `PrismNativeEngine(auto_build=False)` so missing or incompatible shared libraries (`engine/ffi/libprism_engine.so` on Linux, `.dylib` on macOS, `.dll` on Windows) are reported honestly instead of being hidden.

### Resolution

1. Ensure a C++20-capable `g++` compiler is installed and on `PATH` (`g++ --version`).
2. Rebuild `engine/ffi/libprism_engine.so` using the built-in strict `-std=c++20 -shared -fPIC -O2 -Wall -Wextra -Wpedantic -Werror` builder in `prism_app/native_ffi.py`:

```bash
python3 -c "from pathlib import Path; from prism_app.native_ffi import PrismNativeEngine; print(PrismNativeEngine.build_shared_lib(Path('.')))"
```

3. Verify the rebuilt shared library and exported C-ABI symbols:

```bash
# Check doctor status (must show status: "OK", module_count: 35, canvas_determinism: true, tls_ja4_valid: true)
python3 prism.py doctor

# Optional: inspect exported C-ABI symbols directly on Linux
nm -D --defined-only engine/ffi/libprism_engine.so | grep prism_

# Full compliance & C-ABI verification
python3 scripts/security_audit_b06.py
```

If `g++` fails with compiler errors, verify your compiler supports C++20 (`g++ >= 11` recommended) and that none of the files under `engine/src_overlay/prism/` or `engine/ffi/` were truncated.

---

## 4. Android Container Flags (`mobile/android/PrismContainerBridge.kt`)

### Architecture Contract

On Android, Prism isolates profiles at the native container and storage layer via `PrismContainerBridge` using explicit Intent action `org.prismbrowser.action.LAUNCH_PRISM_PROFILE` and attestation extra `org.prismbrowser.extra.ZERO_JS_INJECTION = true`.

`PrismContainerBridge.buildEngineCommandLineArgs()` emits the following native argument vector:

| Engine Target | Package / Activity | Command-Line Flags Emitted |
| --- | --- | --- |
| `PrismEngineTarget.CHROMIUM` (`chromium`) | `org.prismbrowser.chromium` / `PrismChromiumActivity` | `--prism-profile=<profileId>`, `--user-data-dir=<appFilesDir>/prism_profiles/chromium/<profileId>`, optional `--proxy-server=<proxyUri>`, optional `--prism-ephemeral` |
| `PrismEngineTarget.GECKOVIEW` (`geckoview`) | `org.prismbrowser.gecko` / `PrismGeckoActivity` | `--prism-profile=<profileId>`, `-profile <appFilesDir>/prism_profiles/geckoview/<profileId>`, optional `--prism-proxy=<proxyUri>`, optional `--prism-ephemeral` |

### Common Launch Failures & Fixes

- **`IllegalArgumentException: Prism profileId ...`**
  - `profileId` must match `^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$`.
  - Blank strings, `Default`, `.`, `..`, and any value containing `..` are rejected to prevent path traversal and default-profile contamination.
- **`IllegalArgumentException: Initial URL must be a valid http(s) URL`**
  - `initialUrl` must use `http://` or `https://` with a non-empty host.
- **`IllegalArgumentException: Unsupported proxy URI scheme or missing host`**
  - `proxyUri` (when non-null) must use one of `http`, `https`, `socks5`, or `socks5h` with a valid host (e.g., `socks5://127.0.0.1:1080`).
- **Missing Intent Extras or Action Mismatch**
  - Ensure the launcher sends `ACTION_LAUNCH_PRISM_PROFILE` (`org.prismbrowser.action.LAUNCH_PRISM_PROFILE`) with `org.prismbrowser.extra.PRISM_PROFILE_ID`, `org.prismbrowser.extra.ENGINE_TARGET`, `org.prismbrowser.extra.PROFILE_DIR`, and `org.prismbrowser.extra.CLI_ARGS`.
- **Ephemeral Container Cleanup**
  - When `ephemeral = true`, `--prism-ephemeral` is appended and the host Activity should call `PrismContainerBridge.purgeEphemeralProfile(context, engine, profileId)` on session close to remove `<appFilesDir>/prism_profiles/<engineId>/<profileId>`.

---

## 5. iOS Companion WebKit Scope (`mobile/ios/PrismSyncCompanionBridge.swift`)

### Honest Platform Boundary

Apple's iOS platform policy (App Store Review Guideline 2.5.6) prohibits general third-party native C++ browser engines (such as custom Chromium or Gecko runtimes) outside Apple's system WebKit framework.

Prism Browser discloses this honestly via `PrismIOSPlatformDisclosure.current`:

- `companionRole`: `"encrypted_profile_proxy_vault_companion"`
- `appleWebKitRestrictionEnforced`: `true`
- `thirdPartyCppBrowserEnginesAllowed`: `false`
- `systemWebViewEngine`: `"Apple WebKit (WKWebView / WKWebsiteDataStore)"`
- `zeroJsInjection`: `true`

**What iOS Companion does**:

- Synchronizes zero-knowledge encrypted profile envelopes (`prism-sync-v1`), proxy metadata, and RFC 6238 TOTP / `PRSMV1` vault status with a paired Desktop or Android Prism host over loopback or private LAN via `URLSession` (`PrismSyncCompanionBridge`).
- Uses Apple-supported per-profile `WKWebsiteDataStore(forIdentifier:)` containers and `NEProxySettings` / iOS 17+ `ProxyConfiguration` routing (`flutter_studio/ios/Runner/PrismNetworkBridge.swift`).

**What iOS Companion does NOT do**:

- It does **not** run a custom C++20 Chromium/Gecko anti-detect engine on iOS and does **not** inject JavaScript into `WKWebView`. For full C++20 native engine anti-detect profiles, run Prism on Desktop (Windows/macOS/Linux) or Android.

### Common `PrismCompanionError` Issues & Fixes

| Error Case | Cause | Fix |
| --- | --- | --- |
| `disallowedRemoteHost` | Configured companion host is a public IP or external domain. | Point `PrismCompanionEndpoint` strictly to loopback (`localhost`, `127.0.0.1`, `::1`), mDNS `.local`, or a private LAN address (`10.0.0.0/8`, `172.16.0.0/12`, `192.168.0.0/16`, `169.254.0.0/16`, `fc00::/7`, `fe80::/10`). |
| `invalidEndpointURL` | Scheme is not `http`/`https`, host is empty, or port is outside `1..65535`. | Pass a well-formed URL such as `http://192.168.1.20:17777` or `PrismCompanionEndpoint.loopback(port: 17777)`. |
| `invalidProfileId` | Profile ID violates naming/traversal rules. | Use an ID matching `^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$` and avoid `Default`, `.`, or `..`. |
| `httpStatusError` / `transportError` | Paired daemon is stopped, unreachable on LAN, or rejected the bearer token. | Verify the paired host daemon is running and `GET /api/v1/health` returns `status: "ok"` with `js_injection: false`, and confirm `Authorization: Bearer <token>` if auth is enabled. |
| Xcode / SDK build errors on `ProxyConfiguration` | Older Xcode / iOS SDK lacks iOS 17+ `WKWebsiteDataStore` proxy APIs. | Build with Xcode 15+ and iOS 17+ SDK (`flutter build ios --release --no-codesign`). |

---

## 6. Quick Diagnostic & Compliance Checklist

Run these three zero-dependency checks after resolving any issue:

```bash
# 1. Verify Python, g++, libprism_engine.so, patch series, corpus, and registered engines
python3 prism.py doctor

# 2. Verify zero JS injection, zero copyleft/proprietary media strings, FFI symbols, and corpus
python3 scripts/security_audit_b06.py

# 3. Validate the hardware anchor corpus under corpus/anchors/ (must report 0 issues)
python3 corpus/validate_corpus.py
```
