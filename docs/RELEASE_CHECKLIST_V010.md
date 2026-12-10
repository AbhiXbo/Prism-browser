# Prism Browser `v0.1.0` Release Checklist (`v0.1.0-alpha.25` → `v0.1.0-beta.1` Readiness)

- **License:** `MIT OR Apache-2.0`
- **Target Architecture:** Locked 2-Layer Native C++20 (`engine/` + `daemon/prismd` — 49 native C++20 components) + Flutter UI (`app/`)
- **Promotion Gate:** `v0.1.0-alpha.25` → `v0.1.0-beta.1` (and final `v0.1.0` GA sign-off)
- **Security Baseline:** `docs/SECURITY_HARDENING_V010.md`
- **Zero-Placeholder Policy:** Every gate below must exit `0` with `0` compliance violations on the exact commit being tagged `v0.1.0-beta.1` (and re-verified on `v0.1.0`).

## 1. Reproducible Build Environment & Pre-Flight

Pin deterministic build metadata and verify the toolchain before compiling:

```bash
export SOURCE_DATE_EPOCH="$(git log -1 --format=%ct 2>/dev/null || date -u +%s)"
export LC_ALL=C.UTF-8
export TZ=UTC

g++ --version
cmake --version
python3 --version
```

Verify `VERSION`, `LICENSE`, security hardening documentation, and clean working tree state:

```bash
cat VERSION
cat LICENSE
ls -l docs/SECURITY_HARDENING_V010.md docs/SBOM_V010.json
git status --short
```

Checklist:
- [ ] `LICENSE` declares dual `MIT OR Apache-2.0` clean-room licensing.
- [ ] `VERSION` matches the active release target (`0.1.0-alpha.25` on the pre-beta dev branch; bumped to `0.1.0-beta.1` at beta tag time; `0.1.0` at GA).
- [ ] `CHANGELOG.md` documents all `0.1.0-alpha.25` changes and is ready for `0.1.0-beta.1` promotion notes.
- [ ] `docs/SECURITY_HARDENING_V010.md` is present, reviewed, and aligned with the shipped `v0.1.0-alpha.25` binary and daemon controls.
- [ ] `app/web/` does not exist (no web browser target).
- [ ] `app/pubspec.yaml` declares zero third-party runtime packages outside the Flutter/Dart SDK.

## 2. Root `Makefile` Build, Native C++20 Suites & Verification Targets

Run the canonical root `Makefile` workflow from the repository root:

```bash
# 1. Build native C++20 C-ABI shared library (engine/ffi/libprism_engine.so)
make engine

# 2. Build native C++20 Control Plane daemon (daemon/prismd, 49 C++20 components) and run self-test
make test-daemon

# 3. Compile and run all 17/17 standalone native C++20 daemon unit suites (-Werror)
make test-cpp

# 4. Compile and run all 3/3 standalone native C++20 engine C-ABI test suites (-Werror)
make -C engine/tests test

# 5. Generate and verify the deterministic CycloneDX 1.5 JSON SBOM (docs/SBOM_V010.json)
make sbom

# 6. Execute the unified 6/6 CI gate runner (tools/run_all_checks.py)
make check
```

### 2.1 Native C++20 `-Werror` Compilation (`libprism_engine.so` and `prismd`)

Both targets compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2`:

```bash
# Clean rebuild of C-ABI shared library (18 exported symbols, 35 C++20 overlay modules)
make -C engine/ffi clean all

# Clean rebuild of native C++20 Control Plane daemon (49 native C++20 components, OpenSSL AES-256-GCM vault + audit ledger)
make -C daemon clean all

# Run built-in daemon self-test (crypto vault, profile store, audit ledger, C-ABI linkage)
./daemon/prismd --self-test
```

### 2.2 Cross-Platform CMake + Ninja Release Build

Verify the CMake build graph used by `.github/workflows/build-native-prismd.yml`:

```bash
cmake -S daemon -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/prismd --self-test
ctest --test-dir build --output-on-failure
```

### 2.3 Standalone C++20 Daemon Unit Suites (`17/17`) & C++20 Engine Suites (`3/3`)

- **Daemon Unit Suites (`make test-cpp` — `17/17` suites):** Compiles and runs all 17 standalone native C++20 unit suites under `daemon/tests/` covering the 49 native C++20 `prismd` components (vault/ledger/collision units, snapshots & RFC 6238 TOTP, search & proxy probe, bulk proxy parser & engine manifest verifier, metadata & health diagnostics, hardware anchor catalog & sliding-window rate limiter, profile bundles & anchor lookup, capture ops & audit ledger summary, snapshot/relay/cookies/stats verification, fleet summary & profile validator, profile diff & engine summary, capture summary & tag/group queries, audit log search & profile batch status, export manifest & anchor compatibility, profile naming & snapshot retention, anchor recommender & tag/group catalog, and system readiness report & backup bundle verification) under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread`.
- **Engine C-ABI Suites (`make -C engine/tests test` — `3/3` suites):** Compiles and runs all 3 standalone native C++20 engine suites linked against `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread`:
  1. `test_prism_cpp20_overlay_modules` — full 35-module overlay C-ABI functional verification.
  2. `test_prism_cpp20_adversarial_stress` — 8-thread, 12,000-iteration C-ABI determinism and coherence stress suite.
  3. `test_prism_cpp20_memory_and_latency` — memory safety, allocation stability, and latency bounds verification.

Checklist:
- [ ] `make engine` compiles `engine/ffi/libprism_engine.so` cleanly under `-Werror` (`0` warnings, `0` errors).
- [ ] `make test-daemon` compiles all 49 native C++20 `prismd` components cleanly under `-Werror` and exits `0` on `--self-test`.
- [ ] `make test-cpp` compiles and passes `17 / 17` standalone C++20 daemon unit suites with `0` warnings and `0` failures.
- [ ] `make -C engine/tests test` compiles and passes `3 / 3` standalone C++20 engine suites (`test_prism_cpp20_overlay_modules`, `test_prism_cpp20_adversarial_stress`, `test_prism_cpp20_memory_and_latency`) with `0` warnings and `0` failures.
- [ ] CMake + Ninja Release build and `ctest` exit `0`.

## 3. Native C++ Clean-Room Patch Series Verification (`verify_patch_series.py`)

Validate all 355 clean-room Chromium M159 and Gecko 159 patch files, series ordering, unified diff headers, and clean-room constraints:

```bash
python3 tools/verify_patch_series.py
```

Optional CI artifact capture:

```bash
python3 tools/verify_patch_series.py --output /tmp/patch_series_report.json
```

Checklist:
- [ ] Exit code `0`.
- [ ] `355 / 355` validated native C++ clean-room patches (`180` Chromium M159 patches in `engine/chromium_patches/series.txt` + `175` Gecko 159 patches in `engine/gecko_patches/series`).
- [ ] Zero missing, orphaned, or malformed patch files.

## 4. Real-Device Hardware Capture Corpus Validation (`validate_capture_corpus.py`)

Validate all 90 reference real-device hardware captures in `tools/capture/samples/` against native `libprism_engine.so` and verify synthetic cross-realm contradiction rejection:

```bash
python3 tools/capture/validate_capture_corpus.py
```

Run the adversarial cross-layer leak simulator against the capture corpus:

```bash
python3 tools/capture/adversarial_leak_sim.py
```

Checklist:
- [ ] `validate_capture_corpus.py` exits `0` with `90 / 90 PASS` across Windows, macOS, Linux, and Android real-device hardware captures.
- [ ] Native C++20 engine rejects `13 / 13` synthetic cross-realm contradictions.
- [ ] `adversarial_leak_sim.py` exits `0` with zero unhandled leaks.

## 5. Security Hardening & Clean-Room Compliance Verification

Review `docs/SECURITY_HARDENING_V010.md` alongside the automated repository QA and clean-room compliance auditor:

```bash
python3 tools/audit_repo_qa.py
```

Checklist:
- [ ] `docs/SECURITY_HARDENING_V010.md` sign-off complete: loopback-only daemon binding (`127.0.0.1`), OpenSSL AES-256-GCM vault encryption, hash-chained tamper-evident audit ledger, sliding-window loopback rate limiting, engine SHA-256 manifest verification + tamper refusal (`HTTP 409`), and snapshot integrity verification all verified against live daemon tests.
- [ ] `tools/audit_repo_qa.py` exits `0` with overall status `PASS` (`6 / 6` checks).
- [ ] `governance_files`: `7 / 7` required files present and non-empty (`AGENTS.md`, `GEMINI.md`, `LICENSE`, `SECURITY.md`, `CONTRIBUTING.md`, `README.md`, `VERSION`).
- [ ] `no_app_web`: `app/web/` does not exist.
- [ ] `clean_room_compliance`: `0` compliance violations (`0` forbidden terms and `0` forbidden build flags across all scanned text files).
- [ ] `dart_syntax_balance`: all `.dart` files under `app/lib/` have balanced `{}` and `()` delimiters.
- [ ] `github_workflows`: all `.github/workflows/*.yml` files define valid `name:` and `jobs:` keys.
- [ ] `engine_overlay_cpp20_modules`: all `35 / 35` canonical C++20 `.cc` modules exist and are non-empty.

## 6. Unified `6/6` CI Gate Runner (`make check`) & End-to-End `unittest` Suite

Execute the unified 6-gate runner (`verify_patch_series`, `validate_capture_corpus`, `audit_repo_qa`, `generate_coverage_matrix`, `generate_sbom`, and full `unittest` discovery):

```bash
make check
```

Or invoke the full Python `unittest` discovery suite directly with verbose output:

```bash
python3 -m unittest discover -s tools/tests -p "test_*.py" -v
```

Checklist:
- [ ] `make check` exits `0` with `"status": "PASS"` (`6 / 6` CI gates passed, `0` failed).
- [ ] `tools/generate_coverage_matrix.py` exits `0` with complete module-to-patch-to-test coverage mapping across all 35 engine modules and 355 patches.
- [ ] All discovered `tools/tests/test_*.py` suites pass (`OK`, exit code `0`, `0` failures, `0` errors), covering daemon lifecycle, AES-256-GCM encrypted vault, profile persistence, HTTP/SOCKS5 proxy relay + summary, hardware anchor catalog & lookup, loopback rate limiting, engine integrity verification + tamper refusal (`409`), snapshot lookup & tamper rejection, capture lookup/summary & audit ledger search/summary, fleet summary & profile validation, profile diff & engine summary, tag/group & batch-status queries, export manifest & anchor compatibility, profile naming & snapshot retention, anchor recommender & tag/group catalog, system readiness report & backup bundle verification, concurrency/durability, security fuzzing, metadata/diagnostics, bulk proxy parsing, and mobile companion contracts.

## 7. CycloneDX 1.5 SBOM Generation & Verification (`make sbom`)

Generate the deterministic CycloneDX 1.5 JSON SBOM (`docs/SBOM_V010.json`) using `SOURCE_DATE_EPOCH` and verify its JSON structure, verification status, and binary SHA-256 digests:

```bash
# Run root Makefile SBOM target (writes docs/SBOM_V010.json)
make sbom

# Verify valid CycloneDX 1.5 JSON + PASS status
python3 tools/generate_sbom.py | python3 -c '
import json, sys
bom = json.load(sys.stdin)
assert bom["bomFormat"] == "CycloneDX"
assert bom["specVersion"] == "1.5"
props = {p["name"]: p["value"] for p in bom["properties"]}
assert props["prism:verification_status"] == "PASS", props
assert props["prism:error_count"] == "0", props
print("SBOM OK:", bom["metadata"]["component"]["version"], bom["serialNumber"])
'

# Write release SBOM artifact and cross-check binary SHA-256 hashes
python3 tools/generate_sbom.py --out /tmp/prism-browser-v0.1.0-beta.1.cdx.json
sha256sum daemon/prismd engine/ffi/libprism_engine.so
```

Checklist:
- [ ] `make sbom` and `python3 tools/generate_sbom.py` exit `0` and produce valid CycloneDX 1.5 JSON (`docs/SBOM_V010.json`).
- [ ] `prism:verification_status` is `PASS` and `prism:error_count` is `0`.
- [ ] `VERSION` and `LICENSE` (`MIT OR Apache-2.0`) checks pass in `metadata.component.properties`.
- [ ] All 5 locked directories (`engine/`, `daemon/`, `app/`, `tools/`, `docs/`) are scanned with accurate file counts and tree SHA-256 hashes.
- [ ] SHA-256 hashes for `daemon/prismd` and `engine/ffi/libprism_engine.so` in the SBOM match `sha256sum` output verbatim.

## 8. `v0.1.0-alpha.25` → `v0.1.0-beta.1` Promotion & Release Tagging

Only after Sections 1–7 pass on a clean working tree (`make engine`, `make test-daemon` across 49 native C++20 `prismd` components, `make test-cpp` `17/17`, `make -C engine/tests test` `3/3`, `make sbom` CycloneDX 1.5, `make check` `6/6`, `355/355` clean-room patches, `90/90` real-device hardware captures, `docs/SECURITY_HARDENING_V010.md` verified, `0` compliance violations):

1. Update `VERSION` from `0.1.0-alpha.25` to `0.1.0-beta.1` and finalize the `## 0.1.0-beta.1` release notes in `CHANGELOG.md`.
2. Re-run the full verification sequence on the version-bumped commit:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
3. Generate release checksums and SBOM assets:
   ```bash
   sha256sum daemon/prismd engine/ffi/libprism_engine.so > SHA256SUMS.txt
   python3 tools/generate_sbom.py --out prism-browser-v0.1.0-beta.1.cdx.json
   ```
4. Create and push the signed/annotated beta tag:
   ```bash
   git add VERSION CHANGELOG.md docs/SBOM_V010.json
   git commit -m "release: Prism Browser v0.1.0-beta.1"
   git tag -s v0.1.0-beta.1 -m "Prism Browser v0.1.0-beta.1"
   git push origin main --follow-tags
   ```
5. Attach `SHA256SUMS.txt`, `prism-browser-v0.1.0-beta.1.cdx.json`, `docs/SECURITY_HARDENING_V010.md`, and the CI-built platform archives (`linux-x64`, `macos-arm64`, `windows-x64`) to the GitHub Pre-Release for `v0.1.0-beta.1`.
6. For final `v0.1.0` GA promotion after beta soak verification, repeat Steps 1–5 with `VERSION` set to `0.1.0`, SBOM artifact `prism-browser-v0.1.0.cdx.json`, and signed tag `v0.1.0`.
