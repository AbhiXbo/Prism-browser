<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->

# Flutter Desktop Guide (`prism_studio`)

License: `MIT OR Apache-2.0`

`prism_studio` (`app/`, `v0.1.0-alpha.19`) is the cross-platform Flutter Profile Manager for **Prism Browser**. On desktop (`windows`, `linux`, `macos`), it compiles with **zero third-party Dart dependencies** (Dart SDK `>=3.5.0 <4.0.0` and Flutter `>=3.24.0` only) and integrates directly with two native C++20 components:

- **`daemon/prismd`** (`prismd` / `prismd.exe`): Standalone C++20 Control Plane HTTP daemon on `http://127.0.0.1:17777` (`/api/v1/*`).
- **`engine/ffi/libprism_engine`** (`libprism_engine.so` / `libprism_engine.dylib` / `prism_engine.dll`): Native C-ABI shared library exporting 18 symbols across 35 C++20 engine modules, loaded directly via `dart:ffi`.

## 1. Building, Verifying, and Running Flutter Desktop

### Step 1: Build the Native C++20 Engine Library and Daemon

Build both native artifacts before launching or packaging the desktop app (see `docs/CROSS_PLATFORM_BUILD.md` for full toolchain flags):

- **Linux (GNU Make or CMake)**
  ```bash
  make all
  # Equivalent component targets:
  # make -C engine/ffi
  # make -C daemon
  ./daemon/prismd --self-test
  ```
- **macOS (CMake + Ninja + Homebrew OpenSSL 3)**
  ```bash
  OPENSSL_PREFIX="$(brew --prefix openssl@3)"
  cmake -S daemon -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPENSSL_ROOT_DIR="${OPENSSL_PREFIX}"
  cmake --build build --parallel
  ./build/prismd --self-test
  ```
- **Windows (MSVC + CMake + vcpkg OpenSSL)**
  ```powershell
  cmake -S daemon -B build `
    -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows
  cmake --build build --config Release --parallel
  .\build\Release\prismd.exe --self-test
  ```

| Platform | Daemon Binary | FFI Shared Library | Flutter Target |
| :--- | :--- | :--- | :--- |
| Linux | `daemon/prismd` | `engine/ffi/libprism_engine.so` | `linux` |
| macOS | `build/prismd` (or `daemon/prismd`) | `build/libprism_engine.dylib` | `macos` |
| Windows | `build\Release\prismd.exe` | `build\Release\prism_engine.dll` | `windows` |

### Step 2: Run Native C++20 Verification, SBOM Generation, and Repository Checks

From the repository root, run the full `v0.1.0-alpha.19` native test and verification workflow before packaging or cutting a desktop build:

```bash
# 1. Run standalone C++20 daemon unit test suites (daemon/tests/Makefile)
make test-cpp

# 2. Build libprism_engine and run the 3 standalone C++20 engine C-ABI test suites
make -C engine/tests test

# 3. Regenerate the CycloneDX SBOM (docs/SBOM_V010.json)
make sbom

# 4. Run all 6 unified repository verification gates (tools/run_all_checks.py)
make check
```

- `make test-cpp` delegates to `make -C daemon/tests test` and compiles and runs the standalone C++20 `prismd` test suites with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`.
- `make -C engine/tests test` builds `engine/ffi/libprism_engine` and executes `test_prism_cpp20_overlay_modules`, `test_prism_cpp20_adversarial_stress`, and `test_prism_cpp20_memory_and_latency`.
- `make sbom` runs `tools/generate_sbom.py --out docs/SBOM_V010.json` to emit the deterministic SBOM artifact.
- `make check` runs `tools/run_all_checks.py` across all 6 verification gates (`verify_patch_series`, `validate_capture_corpus`, `audit_repo_qa`, `generate_coverage_matrix`, `generate_sbom`, and the `tools/tests` unittest suite).

### Step 3: Run or Build `prism_studio`

From `app/`:

```bash
cd app
flutter pub get

# Development run
flutter run -d linux     # or: macos, windows

# Release desktop bundle
flutter build linux --release    # or: macos, windows

# Unit and widget tests
flutter test
```

### Step 4: How Desktop Connects to `prismd` and `libprism_engine`

1. **Loopback Control Plane (`app/lib/core/backend/prism_backend.dart` & `app/lib/core/api/prism_api_client.dart`)**:
   - On desktop, `createPlatformBackend()` instantiates `DaemonPrismBackend` targeting `http://127.0.0.1:17777` (`/api/v1/*`) with `Sec-Fetch-Site: same-origin` and optional `Authorization: Bearer <token>` headers.
   - You can start `prismd` manually (`./daemon/prismd --host 127.0.0.1 --port 17777 --data-dir ~/.prism-browser`) or let `PrismDaemonManager` manage it automatically (`autoStartDaemon: true`).
   - When `GET /api/v1/health` is unreachable, `PrismDaemonManager` resolves the native binary from an explicit `binaryPath`, the `PRISMD_BINARY` environment variable, or standard relative paths (`<exeDir>/`, `daemon/`, `build/daemon/`), spawns `prismd` with `--host`, `--port`, and optional `--data-dir` (`PRISM_DATA_DIR`), waits for `PRISMD_READY` and a healthy `/api/v1/health` response, and shuts down managed child processes gracefully on `dispose()`.
2. **Direct FFI Binding (`app/lib/core/native/prism_engine_ffi.dart`)**:
   - `PrismEngineFfi.tryOpen()` loads `libprism_engine` via `dart:ffi` using an explicit path, the `PRISM_ENGINE_LIB` environment variable, the platform default library name (`prism_engine.dll`, `libprism_engine.dylib`, or `libprism_engine.so`), or `engine/ffi/` and `../engine/ffi/`.
   - For packaged desktop releases, place the native `prismd` binary and `libprism_engine` shared library alongside the Flutter desktop executable (or set `PRISMD_BINARY` and `PRISM_ENGINE_LIB`).

## 2. `PrismApiClient` Control Plane Endpoints (`v0.1.0-alpha.19`)

`PrismApiClient` (`app/lib/core/api/prism_api_client.dart`) uses only Dart's built-in `dart:io` `HttpClient` and `dart:convert` to call `prismd` over loopback HTTP (`127.0.0.1:17777`). Alongside core profile lifecycle, proxy relay, vault, snapshot, anchor, and audit endpoints, `v0.1.0-alpha.19` exposes the following diagnostics, validation, diff, summary, and tag-query methods:

| `PrismApiClient` Method | HTTP Route | Purpose & Key Response Fields |
| :--- | :--- | :--- |
| `validateProfile(String id)` | `GET /api/v1/profiles/<id>/validate` | Validates a profile against the hardware anchor catalog (`valid`, `profile_id`, `errors`, `warnings`; HTTP `404` on unknown ID). |
| `getFleetSummary()` | `GET /api/v1/fleet/summary` | Returns fleet-wide counts (`total_profiles`, `running_profiles`, `active_relays`, `total_snapshots`, `by_engine_flavor`, `by_anchor_id`). |
| `diffProfiles(String profileA, String profileB)` | `GET /api/v1/profiles/diff?a=<id1>&b=<id2>` | Compares two profiles field-by-field (`profile_a_id`, `profile_b_id`, `identical`, `changed_fields`; HTTP `400` on missing params, `404` on unknown profile). |
| `getEngineSummary()` | `GET /api/v1/engines/summary` | Aggregates SHA-256 registered engine binary status (`total_registered`, `valid_count`, `invalid_count`, `by_engine`). |
| `getCaptureSummary()` | `GET /api/v1/captures/summary` | Summarizes imported real-device captures (`total_captures`, `by_os_family`, `unique_gpu_renderers`). |
| `listProfilesByTag(String tag)` | `GET /api/v1/profiles?tag=<tag>` | Filters profiles case-insensitively by metadata tag via `prismd`'s native C++20 `tag_query` helper. |

All non-2xx responses raise `PrismApiException` with `statusCode`, `message`, optional `errorCode`, and `details` (including `isEngineNotInstalled` when `prismd` refuses to launch without a SHA-256 verified custom Prism engine binary).

## 3. Why `app/web/` Is Intentionally Absent

`app/web/` is intentionally absent and permanently disallowed in this repository:

- **Native browser engines cannot run inside a browser tab**: Anti-detect browser profiles require launching isolated, natively patched Chromium and Gecko processes with real OS-level TLS/JA4 stacks, hardware anchors, and per-profile storage/network isolation. None of these can execute inside a browser tab or WebAssembly sandbox.
- **No FFI or local process supervision**: A Flutter Web target cannot load `libprism_engine` via `dart:ffi`, spawn or supervise `daemon/prismd`, or manage local proxy relays and native browser processes.
- **Zero in-tab JavaScript spoofing**: Prism Browser enforces native C++20 engine-level fidelity and never implements browser-tab JavaScript fingerprint injection.

## 4. Zero Python Runtime Requirement for End Users

End users running Prism Browser on Windows, Linux, or macOS **do not need Python installed**:

- **Pure Native Runtime**: `prism_studio` communicates exclusively with the compiled C++20 `prismd` executable and `libprism_engine` shared library using Dart's built-in `dart:io` and `dart:ffi` libraries.
- **No Python Fallback**: `PrismDaemonManager.resolveBinaryPath()` resolves only the native `prismd` / `prismd.exe` executable and raises a `StateError` if missing rather than falling back to any script runtime.
- **Health-Check Enforcement**: `PrismDaemonHealth.isHealthy` explicitly verifies `status == "ok"`, `daemon == "prismd-cpp20"`, `native_cpp_only == true`, and `python_runtime_required == false` on `GET /api/v1/health`.
- **Developer/CI Scope Only**: Python scripts under `tools/` (such as `make sbom`, `make check`, QA audits, and CI test runners) are strictly for development and release verification and are never shipped or invoked at end-user runtime.
