# Cross-Platform Native Build Guide (`prismd` & `libprism_engine`)

License: `MIT OR Apache-2.0`

Prism Browser's Control Plane daemon (`daemon/prismd`) and C-ABI anti-detect engine library (`engine/ffi/libprism_engine`) compile to standalone native C++20 binaries with **zero Python runtime dependency** for end users. Python 3.10+ is used strictly for developer tooling and CI test runners.

## Build Targets

| Target | Output (Linux) | Output (macOS) | Output (Windows) |
| :--- | :--- | :--- | :--- |
| `prism_engine` | `libprism_engine.so` | `libprism_engine.dylib` | `prism_engine.dll` + `prism_engine.lib` |
| `prismd` | `prismd` | `prismd` | `prismd.exe` |

Both targets compile all 35 C++20 modules under `engine/src_overlay/prism/` with strict warnings-as-errors (`-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2` on GCC/Clang; `/std:c++20 /W4 /WX /permissive- /O2` on MSVC).

---

## 1. Linux (x64 / arm64)

### Prerequisites

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build libssl-dev
```

### Option A: GNU Make

```bash
# Build C-ABI shared library (engine/ffi/libprism_engine.so)
make -C engine/ffi

# Build and self-test native daemon (daemon/prismd)
make -C daemon
./daemon/prismd --self-test
```

### Option B: CMake (3.20+)

```bash
cmake -S daemon -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

# Verify native self-test
./build/prismd --self-test
ctest --test-dir build --output-on-failure
```

To stage CMake outputs into the canonical repository paths expected by the E2E suite:

```bash
cp build/prismd daemon/prismd
cp build/libprism_engine.so engine/ffi/libprism_engine.so
```

---

## 2. macOS (Apple Silicon arm64 / Intel x64)

### Prerequisites

Install Xcode Command Line Tools, CMake, Ninja, and OpenSSL 3 via Homebrew:

```bash
xcode-select --install
brew install cmake ninja openssl@3
```

### Build with CMake

```bash
OPENSSL_PREFIX="$(brew --prefix openssl@3)"

cmake -S daemon -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DOPENSSL_ROOT_DIR="${OPENSSL_PREFIX}"

cmake --build build --parallel

# Verify native self-test
./build/prismd --self-test
ctest --test-dir build --output-on-failure
```

Outputs are produced at `build/prismd` and `build/libprism_engine.dylib`. `prismd` embeds `@executable_path` and `@executable_path/../engine/ffi` in its `RPATH` so it resolves `libprism_engine.dylib` without extra environment variables.

---

## 3. Windows (x64 — MSVC or MinGW)

### Fast path: one-shot PowerShell helper

```powershell
# Requires MSYS2 UCRT64 toolchain (gcc, make, openssl, cmake, ninja)
winget install MSYS2.MSYS2

# From the repository root:
.\tools\windows\build_all.ps1            # engine + prismd + self-test + Flutter Windows app
.\tools\windows\build_all.ps1 -NativeOnly
.\tools\windows\build_all.ps1 -Run       # build then launch prism_studio.exe
```

The helper locates MSYS2 (or uses `MSYS2_ROOT`), builds `engine/ffi/prism_engine.dll`
and `daemon/prismd.exe`, runs `prismd --self-test`, then runs `flutter build windows --release`.
The Flutter runner automatically bundles `engine/ffi/prism_engine.dll` next to `prism_studio.exe`.

### Prerequisites (MSVC + vcpkg)

1. Install Visual Studio 2022 with the **Desktop development with C++** workload (includes MSVC and CMake 3.20+).
2. Install [vcpkg](https://github.com/microsoft/vcpkg) and set `VCPKG_ROOT` to its directory.
3. Install OpenSSL for `x64-windows`:

```powershell
vcpkg install openssl:x64-windows
```

### Build with CMake (MSVC)

```powershell
cmake -S daemon -B build `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows

cmake --build build --config Release --parallel

# Verify native self-test
.\build\Release\prismd.exe --self-test
ctest --test-dir build -C Release --output-on-failure
```

Outputs are produced at `build\Release\prismd.exe`, `build\Release\prism_engine.dll`, and `build\Release\prism_engine.lib`.

### Build with CMake (MinGW-w64 / MSYS2)

From an MSYS2 UCRT64 shell with `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-cmake`, `mingw-w64-ucrt-x86_64-ninja`, and `mingw-w64-ucrt-x86_64-openssl` installed:

```bash
cmake -S daemon -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/prismd.exe --self-test
```

---

## 4. Verification & Continuous Integration

### End-to-End Verification (Dev/CI Only)

After building `daemon/prismd` and `engine/ffi/libprism_engine.so`:

```bash
python3 tools/tests/test_prismd_native_cpp20_e2e.py
```

### GitHub Actions Matrix

`.github/workflows/build-native-prismd.yml` builds, self-tests, runs `tools/tests/test_prismd_native_cpp20_e2e.py`, and uploads SHA-256 verified release binaries for `ubuntu-latest` (`linux-x64`), `macos-latest` (`macos-arm64`), and `windows-latest` (`windows-x64`).
