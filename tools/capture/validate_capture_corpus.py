#!/usr/bin/env python3
# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Real-Device Capture Reference Corpus & Cross-Realm Coherence Validator.

Validates every reference capture JSON in `tools/capture/samples/` against:
  1. `tools/capture/prism_capture_schema.json` required structure and types.
  2. OS / GPU / UA / Client Hints / Screen / Font / Timezone cross-realm coherence.
  3. Native C++20 engine acceptance via `engine/ffi/libprism_engine.so` (`ctypes`),
     including `prism_webgl_validate_pair`, `prism_ua_validate_coherence`,
     `prism_fonts_verify_os_allowlist`, `prism_timezone_validate_iana`,
     `prism_screen_validate_geometry`, and `prism_tls_validate_ja4_profile`.
  4. Native C++20 rejection of synthetic cross-realm contradictions.
"""

from __future__ import annotations

import ctypes
import json
import sys
from pathlib import Path
from typing import Any

CAPTURE_DIR = Path(__file__).resolve().parent
REPO_ROOT = CAPTURE_DIR.parent.parent
SCHEMA_PATH = CAPTURE_DIR / "prism_capture_schema.json"
SAMPLES_DIR = CAPTURE_DIR / "samples"
if sys.platform == "win32":
    LIB_PATH = REPO_ROOT / "engine" / "ffi" / "prism_engine.dll"
elif sys.platform == "darwin":
    LIB_PATH = REPO_ROOT / "engine" / "ffi" / "libprism_engine.dylib"
else:
    LIB_PATH = REPO_ROOT / "engine" / "ffi" / "libprism_engine.so"

OS_REQUIRED_FONTS: dict[str, set[str]] = {
    "windows": {"Segoe UI", "Consolas", "Calibri"},
    "macos": {"SF Pro", "Helvetica Neue", "Menlo"},
    "linux": {"DejaVu Sans", "Ubuntu", "Liberation Sans"},
    "android": {"Roboto", "Noto Sans"},
}

OS_FORBIDDEN_FONTS: dict[str, set[str]] = {
    "windows": {"SF Pro", "Menlo", "Ubuntu", "Roboto", "DejaVu Sans"},
    "macos": {"Segoe UI", "Consolas", "Calibri", "Ubuntu", "Roboto"},
    "linux": {"Segoe UI", "Consolas", "Calibri", "SF Pro", "Menlo", "Helvetica Neue"},
    "android": {"Segoe UI", "Consolas", "Calibri", "SF Pro", "Menlo", "Ubuntu"},
}

OS_EXPECTED_PLATFORM: dict[str, set[str]] = {
    "windows": {"Win32"},
    "macos": {"MacIntel"},
    "linux": {"Linux x86_64", "Linux aarch64"},
    "android": {"Linux armv81", "Linux aarch64"},
}

OS_EXPECTED_CH_PLATFORM: dict[str, str] = {
    "windows": "Windows",
    "macos": "macOS",
    "linux": "Linux",
    "android": "Android",
}

OS_EXPECTED_WEBGPU_BACKENDS: dict[str, set[str]] = {
    "windows": {"d3d12", "d3d11", "vulkan"},
    "macos": {"metal"},
    "linux": {"vulkan", "opengl"},
    "android": {"vulkan", "opengles"},
}

SYNTHETIC_WEBGL_CONTRADICTIONS: list[tuple[str, str, str]] = [
    (
        "windows-metal-apple",
        "windows",
        "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)",
    ),
    (
        "macos-d3d11-nvidia",
        "macos",
        "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)",
    ),
    (
        "linux-d3d11-intel",
        "linux",
        "ANGLE (Intel, Intel(R) Iris(R) Xe Graphics (0x00009A49) Direct3D11 vs_5_0 ps_5_0, D3D11)",
    ),
    (
        "windows-adreno-mobile",
        "windows",
        "Adreno (TM) 750",
    ),
    (
        "android-metal-apple",
        "android",
        "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)",
    ),
    (
        "windows-mesa-linux",
        "windows",
        "ANGLE (Intel, Mesa Intel(R) UHD Graphics (ADL-S GT1), OpenGL 4.6 Mesa 24.2.0)",
    ),
]

SYNTHETIC_UA_CONTRADICTIONS: list[tuple[str, str, str]] = [
    (
        "windows-macos-ua",
        "windows",
        "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36",
    ),
    (
        "macos-windows-ua",
        "macos",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36",
    ),
    (
        "linux-android-ua",
        "linux",
        "Mozilla/5.0 (Linux; Android 15; Pixel 9 Pro) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.7103.60 Mobile Safari/537.36",
    ),
]

SYNTHETIC_FONT_CONTRADICTIONS: list[tuple[str, str, str]] = [
    ("windows-sf-pro", "windows", "SF Pro"),
    ("macos-segoe-ui", "macos", "Segoe UI"),
    ("linux-segoe-ui", "linux", "Segoe UI"),
    ("android-consolas", "android", "Consolas"),
]


class NativePrismEngine:
    """Thin ctypes wrapper over `engine/ffi/libprism_engine.so`."""

    def __init__(self, lib_path: Path) -> None:
        if not lib_path.is_file():
            raise FileNotFoundError(f"Native C++20 library not found: {lib_path}")
        self._lib = ctypes.CDLL(str(lib_path))

        self._lib.prism_engine_version.argtypes = []
        self._lib.prism_engine_version.restype = ctypes.c_char_p

        self._lib.prism_webgl_validate_pair.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        self._lib.prism_webgl_validate_pair.restype = ctypes.c_int32

        self._lib.prism_ua_validate_coherence.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        self._lib.prism_ua_validate_coherence.restype = ctypes.c_int32

        self._lib.prism_fonts_verify_os_allowlist.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
        self._lib.prism_fonts_verify_os_allowlist.restype = ctypes.c_int32

        self._lib.prism_timezone_validate_iana.argtypes = [ctypes.c_char_p]
        self._lib.prism_timezone_validate_iana.restype = ctypes.c_int32

        self._lib.prism_screen_validate_geometry.argtypes = [
            ctypes.c_int32,
            ctypes.c_int32,
            ctypes.c_double,
        ]
        self._lib.prism_screen_validate_geometry.restype = ctypes.c_int32

        self._lib.prism_tls_validate_ja4_profile.argtypes = [ctypes.c_char_p]
        self._lib.prism_tls_validate_ja4_profile.restype = ctypes.c_int32

    @property
    def version(self) -> str:
        raw = self._lib.prism_engine_version()
        return raw.decode("utf-8") if raw else "unknown"

    def webgl_validate_pair(self, os_family: str, renderer: str) -> int:
        return int(
            self._lib.prism_webgl_validate_pair(
                os_family.encode("utf-8"), renderer.encode("utf-8")
            )
        )

    def ua_validate_coherence(self, os_family: str, user_agent: str) -> int:
        return int(
            self._lib.prism_ua_validate_coherence(
                os_family.encode("utf-8"), user_agent.encode("utf-8")
            )
        )

    def font_allowed(self, os_family: str, font_name: str) -> int:
        return int(
            self._lib.prism_fonts_verify_os_allowlist(
                os_family.encode("utf-8"), font_name.encode("utf-8")
            )
        )

    def timezone_valid(self, tz_name: str) -> int:
        return int(self._lib.prism_timezone_validate_iana(tz_name.encode("utf-8")))

    def screen_valid(self, width: int, height: int, dpr: float) -> int:
        return int(self._lib.prism_screen_validate_geometry(width, height, dpr))

    def tls_ja4_valid(self, os_family: str) -> int:
        return int(self._lib.prism_tls_validate_ja4_profile(os_family.encode("utf-8")))


def validate_schema(data: dict[str, Any], schema: dict[str, Any]) -> list[str]:
    errors: list[str] = []
    for req_key in schema.get("required", []):
        if req_key not in data:
            errors.append(f"missing required top-level field: {req_key}")

    props = schema.get("properties", {})
    os_enum = props.get("os_family", {}).get("enum", [])
    if "os_family" in data and os_enum and data["os_family"] not in os_enum:
        errors.append(f"invalid os_family '{data['os_family']}' (expected one of {os_enum})")

    for section_name, section_spec in props.items():
        if section_spec.get("type") == "object" and section_name in data:
            section_val = data[section_name]
            if not isinstance(section_val, dict):
                errors.append(f"section '{section_name}' must be an object")
                continue
            for sub_key in section_spec.get("required", []):
                if sub_key not in section_val:
                    errors.append(f"missing required field '{section_name}.{sub_key}'")
    return errors


def validate_capture_coherence(
    data: dict[str, Any], schema: dict[str, Any], engine: NativePrismEngine
) -> list[str]:
    errors = validate_schema(data, schema)
    if errors:
        return errors

    os_family: str = str(data["os_family"]).lower()
    platform_str: str = str(data["platform"])
    user_agent: str = str(data["user_agent"])
    ch = data["client_hints"]
    screen = data["screen_and_chrome"]
    webgl = data["webgl_parameters"]
    webgpu = data["webgpu_adapter"]
    fonts = data["fonts_inventory"]
    intl = data["intl_and_timezone"]

    renderer: str = str(webgl["unmaskedRenderer"])
    timezone: str = str(intl["timezone"])
    locale: str = str(intl["locale"])
    installed_fonts: list[str] = list(fonts["installedFonts"])
    system_ui_font: str = str(fonts["systemUiFont"])

    # Flat/nested parity for prismd `/api/v1/captures/import` compatibility
    if "gpu_renderer" in data and data["gpu_renderer"] != renderer:
        errors.append("flat gpu_renderer does not match webgl_parameters.unmaskedRenderer")
    if "timezone" in data and data["timezone"] != timezone:
        errors.append("flat timezone does not match intl_and_timezone.timezone")
    if "locale" in data and data["locale"] != locale:
        errors.append("flat locale does not match intl_and_timezone.locale")
    if "system_fonts" in data and list(data["system_fonts"]) != installed_fonts:
        errors.append("flat system_fonts does not match fonts_inventory.installedFonts")

    # Platform & Client Hints coherence
    if platform_str not in OS_EXPECTED_PLATFORM.get(os_family, set()):
        errors.append(f"platform '{platform_str}' is incoherent with os_family '{os_family}'")
    if ch["platform"] != OS_EXPECTED_CH_PLATFORM.get(os_family):
        errors.append(
            f"client_hints.platform '{ch['platform']}' is incoherent with os_family '{os_family}'"
        )
    expected_mobile = os_family == "android"
    if bool(ch["mobile"]) != expected_mobile:
        errors.append(
            f"client_hints.mobile={ch['mobile']} is incoherent with os_family '{os_family}'"
        )

    # WebGPU backend coherence
    backend = str(webgpu["backend"]).lower()
    if backend not in OS_EXPECTED_WEBGPU_BACKENDS.get(os_family, set()):
        errors.append(f"webgpu_adapter.backend '{backend}' is incoherent with os_family '{os_family}'")

    # Screen, touch, and OS chrome coherence
    if screen["availWidth"] > screen["width"] or screen["availHeight"] > screen["height"]:
        errors.append("screen availWidth/availHeight exceeds screen width/height")
    if expected_mobile:
        if screen["maxTouchPoints"] < 1:
            errors.append("android mobile capture must report maxTouchPoints >= 1")
        if screen["scrollbarWidth"] != 0:
            errors.append("android mobile capture must report scrollbarWidth == 0")
        if "Mobile" not in user_agent:
            errors.append("android mobile capture UA must include 'Mobile'")
    else:
        if screen["maxTouchPoints"] != 0:
            errors.append(f"desktop {os_family} capture should have maxTouchPoints == 0")
        if os_family == "macos" and screen["scrollbarWidth"] != 0:
            errors.append("macos capture should report overlay scrollbarWidth == 0")
        if os_family in {"windows", "linux"} and screen["scrollbarWidth"] <= 0:
            errors.append(f"{os_family} capture should report positive scrollbarWidth")

    # Font inventory coherence (required OS anchors + forbidden cross-OS fonts)
    font_set = set(installed_fonts)
    missing_anchors = OS_REQUIRED_FONTS.get(os_family, set()) - font_set
    if missing_anchors:
        errors.append(f"missing expected {os_family} anchor fonts: {sorted(missing_anchors)}")
    forbidden_found = OS_FORBIDDEN_FONTS.get(os_family, set()) & font_set
    if forbidden_found:
        errors.append(f"forbidden cross-OS fonts present for {os_family}: {sorted(forbidden_found)}")
    if system_ui_font not in font_set:
        errors.append(f"systemUiFont '{system_ui_font}' missing from installedFonts")

    # Native C++20 C-ABI validation gates
    if engine.webgl_validate_pair(os_family, renderer) != 1:
        errors.append(
            f"native C++20 prism_webgl_validate_pair rejected ({os_family}, {renderer!r})"
        )
    if engine.ua_validate_coherence(os_family, user_agent) != 1:
        errors.append(
            f"native C++20 prism_ua_validate_coherence rejected ({os_family}, {user_agent!r})"
        )
    if engine.timezone_valid(timezone) != 1:
        errors.append(f"native C++20 prism_timezone_validate_iana rejected {timezone!r}")
    if engine.screen_valid(int(screen["width"]), int(screen["height"]), float(screen["dpr"])) != 1:
        errors.append(
            f"native C++20 prism_screen_validate_geometry rejected "
            f"({screen['width']}x{screen['height']}@{screen['dpr']})"
        )
    if engine.tls_ja4_valid(os_family) != 1:
        errors.append(f"native C++20 prism_tls_validate_ja4_profile rejected {os_family!r}")

    disallowed_native = [f for f in installed_fonts if engine.font_allowed(os_family, f) != 1]
    if disallowed_native:
        errors.append(
            f"native C++20 prism_fonts_verify_os_allowlist rejected fonts for {os_family}: "
            f"{disallowed_native}"
        )

    return errors


def verify_synthetic_contradictions(engine: NativePrismEngine) -> list[str]:
    failures: list[str] = []
    for label, os_family, renderer in SYNTHETIC_WEBGL_CONTRADICTIONS:
        rc = engine.webgl_validate_pair(os_family, renderer)
        if rc != 0:
            failures.append(
                f"contradiction '{label}' was NOT rejected by prism_webgl_validate_pair (rc={rc})"
            )

    for label, os_family, ua in SYNTHETIC_UA_CONTRADICTIONS:
        rc = engine.ua_validate_coherence(os_family, ua)
        if rc != 0:
            failures.append(
                f"contradiction '{label}' was NOT rejected by prism_ua_validate_coherence (rc={rc})"
            )

    for label, os_family, font in SYNTHETIC_FONT_CONTRADICTIONS:
        rc = engine.font_allowed(os_family, font)
        if rc != 0:
            failures.append(
                f"contradiction '{label}' was NOT rejected by prism_fonts_verify_os_allowlist (rc={rc})"
            )
    return failures


def main() -> int:
    if not SCHEMA_PATH.is_file():
        print(f"ERROR: Schema not found: {SCHEMA_PATH}", file=sys.stderr)
        return 1
    schema = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))

    engine = NativePrismEngine(LIB_PATH)
    sample_files = sorted(SAMPLES_DIR.glob("*.json"))
    if not sample_files:
        print(f"ERROR: No sample capture JSON files found in {SAMPLES_DIR}", file=sys.stderr)
        return 1

    print(f"Prism Real-Device Capture Corpus Validator (native libprism_engine {engine.version})")
    passed = 0
    for sample_path in sample_files:
        data = json.loads(sample_path.read_text(encoding="utf-8"))
        errs = validate_capture_coherence(data, schema, engine)
        if errs:
            print(f"  [FAIL] {sample_path.name}")
            for err in errs:
                print(f"         - {err}")
        else:
            passed += 1
            print(
                f"  [PASS] {sample_path.name} "
                f"(os={data['os_family']}, tz={data['intl_and_timezone']['timezone']}, "
                f"gpu={data['webgl_parameters']['unmaskedRenderer']})"
            )

    contradiction_failures = verify_synthetic_contradictions(engine)
    total_contradictions = (
        len(SYNTHETIC_WEBGL_CONTRADICTIONS)
        + len(SYNTHETIC_UA_CONTRADICTIONS)
        + len(SYNTHETIC_FONT_CONTRADICTIONS)
    )
    if contradiction_failures:
        print("  [FAIL] Native C++20 synthetic contradiction rejection gate:")
        for cf in contradiction_failures:
            print(f"         - {cf}")
    else:
        print(
            f"  [PASS] Native C++20 rejected {total_contradictions}/{total_contradictions} "
            f"synthetic cross-realm contradictions"
        )

    total = len(sample_files)
    all_ok = (passed == total) and (total >= 5) and not contradiction_failures
    print(f"Result: {passed}/{total} PASS")
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
