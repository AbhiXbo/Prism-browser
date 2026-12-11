# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser — Flutter FFI, Wave 20-21 Endpoints & Desktop Runner Contract Tests.

Stdlib-only Python 3 unittest suite verifying:
  1. 100% C-ABI parity: parses every `PRISM_CABI_EXPORT` `prism_*` symbol from
     `engine/ffi/prism_cabi.h` (>= 38 symbols) and asserts every single symbol
     is referenced and bound in `app/lib/core/native/prism_engine_ffi.dart`.
  2. Wave 20-21 privacy endpoint wiring: asserts `tls-keyshare-weblocks-guard`,
     `resize-observer-text-audit`, `privacy-sandbox-fpi-guard`, and
     `loaf-quic-datagram-audit` are present in
     `app/lib/core/api/prism_api_client.dart` and their client methods are
     referenced in `app/lib/screens/diagnostics_screen.dart`.
  3. Strict 2-Layer Native C++20 + Flutter architecture: asserts `app/web`
     does not exist and Linux/macOS/Windows desktop runner directories
     (`app/linux`, `app/macos`, `app/windows`) exist with required runner files.
  4. Clean-room license and compliance hygiene across the verified C-ABI,
     Flutter client, diagnostics screen, and desktop runner files.
"""

from __future__ import annotations

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parent.parent.parent
CABI_HEADER = ROOT / "engine" / "ffi" / "prism_cabi.h"
FLUTTER_FFI_DART = ROOT / "app" / "lib" / "core" / "native" / "prism_engine_ffi.dart"
FLUTTER_API_CLIENT_DART = ROOT / "app" / "lib" / "core" / "api" / "prism_api_client.dart"
FLUTTER_DIAGNOSTICS_DART = ROOT / "app" / "lib" / "screens" / "diagnostics_screen.dart"
APP_DIR = ROOT / "app"
APP_WEB_DIR = APP_DIR / "web"

MIN_CABI_SYMBOLS = 38

CABI_EXPORT_SYMBOL_RE = re.compile(
    r"^\s*PRISM_CABI_EXPORT\b[^;()]*?\b(prism_[a-z0-9_]+)\s*\(",
    re.MULTILINE,
)

PRIVACY_GUARD_ENDPOINTS: tuple[tuple[str, str], ...] = (
    ("tls-keyshare-weblocks-guard", "getTlsKeyshareWeblocksGuard"),
    ("resize-observer-text-audit", "getResizeObserverTextAudit"),
    ("privacy-sandbox-fpi-guard", "getPrivacySandboxFpiGuard"),
    ("loaf-quic-datagram-audit", "getLoafQuicDatagramAudit"),
)

REQUIRED_DESKTOP_RUNNERS: dict[str, tuple[str, ...]] = {
    "linux": (
        "CMakeLists.txt",
        "main.cc",
        "my_application.cc",
    ),
    "macos": (
        "Runner/AppDelegate.swift",
        "Runner/MainFlutterWindow.swift",
        "Runner/Info.plist",
        "Runner/DebugProfile.entitlements",
    ),
    "windows": (
        "CMakeLists.txt",
        "runner/main.cpp",
    ),
}

BINARY_EXTENSIONS: frozenset[str] = frozenset(
    {
        ".a",
        ".bin",
        ".class",
        ".dll",
        ".dylib",
        ".exe",
        ".gif",
        ".gz",
        ".ico",
        ".jar",
        ".jpeg",
        ".jpg",
        ".o",
        ".pdf",
        ".png",
        ".pyc",
        ".so",
        ".tar",
        ".ttf",
        ".wasm",
        ".webp",
        ".woff",
        ".woff2",
        ".zip",
    }
)


def _build_forbidden_compliance_terms() -> tuple[tuple[str, str], ...]:
    """Construct forbidden compliance terms dynamically to avoid self-matching."""
    return (
        ("proprietary_drm", "wide" + "vine"),
        ("proprietary_drm", "fair" + "play_drm"),
        ("copyleft_license", "a" + "gpl"),
        ("copyleft_license", "gpl" + "v2"),
        ("copyleft_license", "gpl" + "v3"),
        ("copyleft_license", "gpl" + "-2.0"),
        ("copyleft_license", "gpl" + "-3.0"),
        ("js_injection", "addscripttoevaluate" + "onnewdocument"),
        ("js_injection", "stealth_" + "extension.py"),
        ("js_injection", "inject_" + "prism"),
        ("copyleft_fork", "camou" + "fox"),
    )


def _is_binary_file(path: Path) -> bool:
    if path.suffix.lower() in BINARY_EXTENSIONS:
        return True
    try:
        with path.open("rb") as fh:
            sample = fh.read(8192)
    except OSError:
        return True
    return b"\x00" in sample


def _extract_cabi_exported_symbols(header_text: str) -> list[str]:
    return CABI_EXPORT_SYMBOL_RE.findall(header_text)


class TestFlutterFfiCabiParity(unittest.TestCase):
    """Contract 1: 100% C-ABI parity between prism_cabi.h and prism_engine_ffi.dart."""

    @classmethod
    def setUpClass(cls) -> None:
        cls.cabi_text = CABI_HEADER.read_text(encoding="utf-8")
        cls.ffi_dart_text = FLUTTER_FFI_DART.read_text(encoding="utf-8")
        cls.exported_symbols = _extract_cabi_exported_symbols(cls.cabi_text)

    def test_cabi_header_and_ffi_dart_exist_and_non_empty(self) -> None:
        self.assertTrue(CABI_HEADER.is_file(), f"Missing C-ABI header: {CABI_HEADER}")
        self.assertTrue(
            FLUTTER_FFI_DART.is_file(),
            f"Missing Flutter FFI bridge: {FLUTTER_FFI_DART}",
        )
        self.assertGreater(len(self.cabi_text.strip()), 0)
        self.assertGreater(len(self.ffi_dart_text.strip()), 0)

    def test_cabi_exported_symbol_count_at_least_38_and_unique(self) -> None:
        self.assertGreaterEqual(
            len(self.exported_symbols),
            MIN_CABI_SYMBOLS,
            f"Expected >= {MIN_CABI_SYMBOLS} PRISM_CABI_EXPORT prism_* symbols, "
            f"found {len(self.exported_symbols)}",
        )
        self.assertEqual(
            len(self.exported_symbols),
            len(set(self.exported_symbols)),
            "Duplicate PRISM_CABI_EXPORT symbol declarations found in prism_cabi.h",
        )

    def test_every_cabi_symbol_referenced_in_prism_engine_ffi_dart(self) -> None:
        missing_symbols = [
            symbol
            for symbol in self.exported_symbols
            if f"'{symbol}'" not in self.ffi_dart_text
            and f'"{symbol}"' not in self.ffi_dart_text
        ]
        self.assertEqual(
            missing_symbols,
            [],
            f"C-ABI symbols missing from prism_engine_ffi.dart: {missing_symbols}",
        )

    def test_every_cabi_symbol_bound_via_lookup_function(self) -> None:
        lookup_pattern_template = r"lookupFunction<[^>]+>\(\s*['\"]{sym}['\"]\s*,?\s*\)"
        unbound_symbols = [
            symbol
            for symbol in self.exported_symbols
            if re.search(
                lookup_pattern_template.format(sym=re.escape(symbol)),
                self.ffi_dart_text,
                re.DOTALL,
            )
            is None
        ]
        self.assertEqual(
            unbound_symbols,
            [],
            f"C-ABI symbols not bound via DynamicLibrary.lookupFunction: {unbound_symbols}",
        )


class TestWave20And21PrivacyEndpointWiring(unittest.TestCase):
    """Contract 2: Wave 20-21 privacy endpoints in PrismApiClient and DiagnosticsScreen."""

    @classmethod
    def setUpClass(cls) -> None:
        cls.api_client_text = FLUTTER_API_CLIENT_DART.read_text(encoding="utf-8")
        cls.diagnostics_text = FLUTTER_DIAGNOSTICS_DART.read_text(encoding="utf-8")

    def test_api_client_and_diagnostics_files_exist(self) -> None:
        self.assertTrue(
            FLUTTER_API_CLIENT_DART.is_file(),
            f"Missing API client: {FLUTTER_API_CLIENT_DART}",
        )
        self.assertTrue(
            FLUTTER_DIAGNOSTICS_DART.is_file(),
            f"Missing diagnostics screen: {FLUTTER_DIAGNOSTICS_DART}",
        )

    def test_wave_20_21_endpoints_present_in_api_client(self) -> None:
        for slug, method_name in PRIVACY_GUARD_ENDPOINTS:
            with self.subTest(endpoint=slug, method=method_name):
                endpoint_path = f"/api/v1/privacy/{slug}"
                self.assertIn(
                    endpoint_path,
                    self.api_client_text,
                    f"Missing endpoint path {endpoint_path} in prism_api_client.dart",
                )
                method_binding_re = re.compile(
                    rf"Future<Map<String,\s*dynamic>>\s+{re.escape(method_name)}\s*\(\s*\)\s*=>\s*"
                    rf"_request\(\s*'GET'\s*,\s*'{re.escape(endpoint_path)}'\s*\)\s*;",
                    re.MULTILINE,
                )
                self.assertRegex(
                    self.api_client_text,
                    method_binding_re,
                    f"Expected method {method_name}() -> GET {endpoint_path} "
                    f"in prism_api_client.dart",
                )

    def test_wave_20_21_client_methods_referenced_in_diagnostics_screen(self) -> None:
        for slug, method_name in PRIVACY_GUARD_ENDPOINTS:
            with self.subTest(endpoint=slug, method=method_name):
                self.assertRegex(
                    self.diagnostics_text,
                    rf"\b_client\.{re.escape(method_name)}\b",
                    f"Expected _client.{method_name} reference in diagnostics_screen.dart",
                )


class TestStrictTwoLayerDesktopRunnerArchitecture(unittest.TestCase):
    """Contract 3: Strict 2-Layer Native C++20 + Flutter architecture (no app/web)."""

    def test_app_web_directory_does_not_exist(self) -> None:
        self.assertFalse(
            APP_WEB_DIR.exists(),
            f"Strict 2-Layer native architecture violated: {APP_WEB_DIR} must not exist",
        )

    def test_desktop_runner_directories_and_required_files_exist(self) -> None:
        for platform_name, required_files in REQUIRED_DESKTOP_RUNNERS.items():
            runner_dir = APP_DIR / platform_name
            with self.subTest(platform=platform_name):
                self.assertTrue(
                    runner_dir.is_dir(),
                    f"Missing Flutter desktop runner directory: {runner_dir}",
                )
                for rel_path in required_files:
                    target = runner_dir / rel_path
                    self.assertTrue(
                        target.is_file(),
                        f"Missing required {platform_name} runner file: {target}",
                    )
                    self.assertGreater(
                        target.stat().st_size,
                        0,
                        f"Required {platform_name} runner file is empty: {target}",
                    )


class TestCleanRoomComplianceHygiene(unittest.TestCase):
    """Contract 4: MIT OR Apache-2.0 license headers and zero forbidden terms."""

    def test_spdx_headers_present_on_core_files(self) -> None:
        for path in (
            CABI_HEADER,
            FLUTTER_FFI_DART,
            FLUTTER_API_CLIENT_DART,
            FLUTTER_DIAGNOSTICS_DART,
            Path(__file__).resolve(),
        ):
            with self.subTest(file=path.relative_to(ROOT).as_posix()):
                head = "\n".join(path.read_text(encoding="utf-8").splitlines()[:10])
                self.assertIn(
                    "SPDX-License-Identifier: MIT OR Apache-2.0",
                    head,
                    f"Missing MIT OR Apache-2.0 SPDX header in {path}",
                )

    def test_zero_forbidden_compliance_terms(self) -> None:
        forbidden_terms = _build_forbidden_compliance_terms()
        files_to_scan: list[Path] = [
            CABI_HEADER,
            FLUTTER_FFI_DART,
            FLUTTER_API_CLIENT_DART,
            FLUTTER_DIAGNOSTICS_DART,
            Path(__file__).resolve(),
        ]
        for platform_name in REQUIRED_DESKTOP_RUNNERS:
            runner_dir = APP_DIR / platform_name
            if runner_dir.is_dir():
                for candidate in sorted(runner_dir.rglob("*")):
                    if candidate.is_file() and not _is_binary_file(candidate):
                        files_to_scan.append(candidate)

        violations: list[str] = []
        for path in files_to_scan:
            text_lower = path.read_text(encoding="utf-8", errors="ignore").lower()
            for category, term in forbidden_terms:
                if term in text_lower:
                    violations.append(
                        f"{path.relative_to(ROOT).as_posix()} [{category}]: {term}"
                    )

        self.assertEqual(
            violations,
            [],
            f"Forbidden compliance terms detected: {violations}",
        )


if __name__ == "__main__":
    unittest.main()
