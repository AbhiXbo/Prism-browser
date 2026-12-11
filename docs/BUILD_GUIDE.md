<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser Build & Verification Guide (`v0.1.0-alpha.88`)

## 1. Quick Local Verification

Prerequisites: Python 3.10+, a C++20 compiler (`g++` or `clang++`), `make`, and Flutter `>=3.24.0` / Dart `>=3.5.0` (CI pins Flutter `3.44.0`). The C++20 and `prismd` builds are supported with GCC/Clang on Linux and macOS; Windows uses MinGW-w64 from Git Bash or MSYS2.

```bash
# 1. Validate the 20 hardware-anchor corpus JSONs (0 issues expected)
python3 corpus/validate_corpus.py

# 2. Validate the tracked patch series and re-apply it to the pinned upstream trees
python3 tools/verify_patch_series.py
python3 tools/verify_engine_patch_apply.py --engine both --workdir /tmp/prism-gate

# 3. Compile the 35 C++20 modules into libprism_engine and build prismd
make -C engine/ffi all
make -C daemon all
make -C daemon test          # runs prismd --self-test

# 4. Flutter Profile Manager checks
cd app
flutter pub get
flutter analyze
flutter test
```

The patch-application gate is the authority for engine integration: it clones only the files each series touches, then applies every patch with plain `git apply` (no `--3way`) against Chromium `159.0.8131.1` and Firefox `FIREFOX_159_0_RELEASE`.

## 2. Building Native Patched Chromium (M159)

A full Chromium build needs a Chromium `src/` checkout (outside this source archive) with `depot_tools` (`gn`, `autoninja`), **>=150 GB free disk**, and several hours. The integration series is pinned to Chromium `159.0.8131.1`.

```bash
# Apply-check the 5-patch series, overlay, and GN args (no compile)
python3 tools/verify_engine_patch_apply.py \
  --engine chromium --workdir /tmp/prism-gate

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

The builder copies `engine/src_overlay/prism/` into the checkout, applies `engine/chromium_patches/series.txt` with plain `git apply`, and writes `out/<out-dir>/args.gn` before running `gn gen` and `autoninja`. GitHub-hosted runners cannot complete a full Chromium compile; use a self-hosted runner.

## 3. Building Native Patched Gecko (Firefox 159)

The integration series is pinned to Firefox `FIREFOX_159_0_RELEASE` and contains 3 patches (overlay `DIRS` wiring, `XRE_mainInit` profile load, `Navigator.webdriver` guard). A full build needs **>=80 GB free disk**.

```bash
# Apply-check the 3-patch series against the pinned upstream tree
python3 tools/verify_engine_patch_apply.py \
  --engine gecko --workdir /tmp/prism-gate

# Copies the overlay, applies patches, installs mozconfig, then runs `./mach build`
python3 engine/build/build_prism_gecko.py \
  --gecko-src /path/to/firefox \
  --target linux-x64
```

Run `./mach bootstrap --application-choice=browser` once in the Gecko checkout before a full build.

## 4. Building the Flutter Profile Manager (Desktop & Mobile)

Requires Flutter SDK `>=3.24.0` and Dart `>=3.5.0` (CI pins Flutter `3.44.0`):

```bash
cd app
flutter pub get
flutter analyze

# Desktop Profile Manager (Windows, Linux, macOS)
flutter build linux --release
flutter build windows --release
flutter build macos --release

# Mobile (Android container / iOS Companion)
flutter build apk --release
flutter build ios --release --no-codesign
```

> **Note on iOS Companion**: Building the iOS Companion target compiles `app/ios/Runner/PrismNetworkBridge.swift` and `AppDelegate.swift` (Xcode 15+ / iOS 17+ SDK recommended for per-profile `WKWebsiteDataStore(forIdentifier:)` and `ProxyConfiguration`). Apple does not permit third-party browser engines outside WebKit, so iOS remains a companion app, not a patched engine target.

## 5. Running `prismd` Locally

`prismd` is a single native C++20 binary with no Python runtime dependency. It binds strictly to loopback.

```bash
make -C daemon
./daemon/prismd --host 127.0.0.1 --port 17777 --data-dir ./prismd-data
```

Register a built engine so `EngineRegistry` can verify its SHA-256 digest:

```bash
curl -sS -X POST http://127.0.0.1:17777/api/v1/engines/register \
  -H 'Content-Type: application/json' \
  -d '{"engine":"chromium","version":"M159","binary_path":"/path/to/chromium/src/out/PrismRelease/chrome"}'

curl -sS http://127.0.0.1:17777/api/v1/engines/verify-all
```

A missing, tampered, or stock binary is rejected; Prism never fakes anti-detect on an unpatched browser.

## 6. Native Engine & Multi-Platform CI Workflows

- **`.github/workflows/build-native-engines.yml`** (Native Engine CI):
  1. `preflight-policy-check`: Audits GN args (`common.gni`, `linux-x64.gn`, `windows-x64.gn`, `macos-arm64.gn`) and `mozconfig.linux-x64` for zero proprietary DRM/codec flags, applies the real 5+3 patch series to sparse clones of the pinned upstream revisions (`tools/verify_engine_patch_apply.py`), and dry-runs the Gecko builder.
  2. `build-chromium-m159`: Matrix across `linux-x64`, `windows-x64`, and `macos-arm64` supporting `dry-run` (real `git apply --check` against the pinned tree) and `full` builds, producing `EngineRegistry`-compatible archives and `prism_engine_manifest.json`. Full builds require a self-hosted runner with >=150 GB free disk.
  3. `build-gecko-159`: Matrix across `linux-x64`, `windows-x64`, and `macos-arm64` supporting `dry-run` and `full` builds through `engine/build/build_prism_gecko.py` (overlay + 3 patches + mozconfig). Full builds require a self-hosted runner with >=80 GB free.
  4. `aggregate-sha256sums`: Merges per-target `SHA256SUMS.txt` files into a unified release checksum manifest.
- **`.github/workflows/build-prism-flutter-cpp20.yml`**: Validates all 35 C++20 modules (`-Werror`), `libprism_engine.so`, the anchor corpus, E2E suites, and 5-platform Flutter builds (`linux`, `windows`, `macos`, `android`, `ios`; zero `flutter build web`).
- **`.github/workflows/build-native-prismd.yml`**: Builds and self-tests the native `prismd` control plane and its standalone C++20 test suites.
- **`.github/workflows/prism-ci.yml`**: Runs the repository/patch/corpus/security audit gates on every push and pull request.
