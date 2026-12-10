# Prism Browser Build & Verification Guide (`v0.0.1-alpha-b12`)

## 1. Quick Local Verification (Python 3.10+ & g++ C++20)

No `pip install` is required for the local Control Plane, standalone sync server, security audit tool, or test suite:

```bash
# 1. Check environment & compiled C-ABI engine
python3 prism.py doctor

# 2. Validate all 20 Hardware Anchor Corpus JSONs (must report 0 issues)
python3 corpus/validate_corpus.py

# 3. Run the standalone v0.0.1-alpha-b12 security & architecture audit (JSON report)
python3 scripts/security_audit_b06.py

# 4. Compile all 35 C++20 modules (-Werror), test libprism_engine.so, C++20 invariants,
#    zero-knowledge E2EE sync, and run the full E2E suite
python3 -m unittest tests/test_prism_v0_e2e.py -v

# 5. Start the local Control Plane daemon on http://127.0.0.1:17777
python3 prism.py server
```

## 2. Building Native Patched Chromium (M144–M159)

Full Chromium builds require a Chromium `src/` checkout (outside this source archive) with `depot_tools` (`gn`, `autoninja`):

```bash
# Dry-run validation of overlay, 24 Chromium C++ patches (series.txt), and GN args
python3 engine/build/build_prism_chromium.py \
  --chromium-src /path/to/chromium/src \
  --target linux-x64 \
  --dry-run

# Real build (supported targets: linux-x64, macos-arm64, windows-x64)
python3 engine/build/build_prism_chromium.py \
  --chromium-src /path/to/chromium/src \
  --target linux-x64 \
  --out-dir PrismRelease
```

A containerized Linux builder definition is also provided at `engine/build/Dockerfile.chromium-builder`.

## 3. Building Native Patched Gecko (Firefox 159)

Apply the 18 patches listed in `engine/gecko_patches/series` onto a Gecko 159 checkout and build using `engine/build/mozconfig.linux-x64`:

```bash
export MOZCONFIG="$(pwd)/engine/build/mozconfig.linux-x64"
./mach build
```

## 4. Building the Flutter Profile Manager (Desktop & Mobile)

Requires Flutter SDK `>=3.24.0` and Dart `>=3.5.0`:

```bash
cd flutter_studio
flutter pub get
flutter analyze

# Desktop Profile Manager (Windows, Linux, macOS)
flutter build linux --release
flutter build windows --release
flutter build macos --release

# Mobile (Android container / iOS Companion with PrismNetworkBridge.swift)
flutter build apk --release
flutter build ios --release --no-codesign
```

> **Note on iOS Companion**: Building the iOS Companion target compiles `flutter_studio/ios/Runner/PrismNetworkBridge.swift` and `AppDelegate.swift` (Xcode 15+ / iOS 17+ SDK recommended for per-profile `WKWebsiteDataStore(forIdentifier:)` and `ProxyConfiguration`).

## 5. Running the Standalone Zero-Knowledge Sync Server (`sync_server_v1`)

`sync_server_v1/server.py` runs with Python 3.11+ standard library only (SQLite WAL persistence + monotonic fencing-token locks):

```bash
export PRISM_SYNC_TOKEN="replace-with-strong-random-bearer-token"
python3 sync_server_v1/server.py --host 127.0.0.1 --port 17888 --db ./prism_sync.db
```

Client-side envelope encryption (`prism_app/sync_engine.py`) encrypts and authenticates all profile payloads before upload; passphrases never leave client devices.

## 6. Native Engine & Multi-Platform CI Workflows

- **`.github/workflows/build-native-engines.yml`** (Native Engine CI):
  1. `preflight-policy-check`: Audits GN args (`common.gni`, `linux-x64.gn`, `windows-x64.gn`, `macos-arm64.gn`) and `mozconfig.linux-x64` for zero proprietary DRM/codec flags and validates patch series integrity.
  2. `build-chromium-m159`: Matrix across `linux-x64`, `windows-x64`, and `macos-arm64` supporting `dry-run` and `full` builds, producing `EngineRegistry`-compatible archives and `prism_engine_manifest.json`.
  3. `build-gecko-159`: `linux-x64` dry-run and full Gecko 159 builds using `mozconfig.linux-x64`.
  4. `aggregate-sha256sums`: Merges per-target `SHA256SUMS.txt` files into a unified release checksum manifest.
- **`.github/workflows/build-prism-flutter-cpp20.yml`**: Validates all 35 C++20 modules (`-Werror`), `libprism_engine.so`, the 20-anchor corpus (`corpus/validate_corpus.py`), E2E suite, and 5-platform Flutter builds (`linux`, `windows`, `macos`, `android`, `ios`; zero `flutter build web`).
- **`mobile/.github/workflows/build-android-companion.yml`**: Builds and verifies the Android companion container bridge.
