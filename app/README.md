# Prism Studio (`app/`)

Cross-platform Flutter Profile Manager (`prism_studio`, `v0.1.0-alpha.90`, `MIT OR Apache-2.0`) for **Prism Browser**. Built with **zero third-party Dart dependencies** (Dart SDK + Flutter SDK only) and **zero Python runtime dependency**, communicating directly with the native C++20 Control Plane daemon (`daemon/prismd`) and `engine/ffi/libprism_engine` (`dart:ffi`).

## Platform Targets

- **Desktop (`windows/`, `linux/`, `macos/`)**: Full Profile Manager UI connecting to `daemon/prismd` over loopback HTTP (`127.0.0.1:17777`, `/api/v1/*`) and binding `libprism_engine` via `dart:ffi`. Manages isolated browser profiles, hardware anchors, proxy relays, encrypted vaults, and verified native Chromium/Gecko launches.
- **Mobile — Android (`android/`, `mobile_bridges/android/`)**: Native Android target with Kotlin container and network routing bridges (`PrismContainerBridge.kt`) for isolated mobile profile sessions and native engine integration.
- **Mobile — iOS (`ios/`, `mobile_bridges/ios/`)**: **Profile/Vault Companion only** (`PrismDaemonCompanionClient.swift`, `PrismNetworkBridge.swift`, `PrismSyncCompanionBridge.swift`). Because Apple restricts third-party C++ browser engines outside WebKit, the iOS target is strictly a profile management, encrypted vault, and sync companion—never claiming to host patched Chromium or Gecko engines.
- **Zero `app/web/` Target**: `app/web/` is intentionally absent and permanently disallowed. A native browser engine cannot run inside another browser tab, and Prism Browser never uses in-tab JavaScript spoofing.

## Running Against `daemon/prismd`

1. Build and start the native C++20 engine library and `prismd` daemon from the repository root:

```bash
make -C engine/ffi
make -C daemon
./daemon/prismd --host 127.0.0.1 --port 17777 --data-dir ~/.prism-browser
```

2. Launch `prism_studio` from `app/`:

```bash
cd app
flutter pub get
flutter run -d linux   # or: windows, macos, android, ios
```

3. Run Flutter widget tests:

```bash
cd app
flutter test
```
