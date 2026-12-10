#!/usr/bin/env python3
# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Adversarial Cross-Realm Leak Simulator & Real-Device Corpus Verifier.

Performs three verification stages across all captures in `tools/capture/samples/`:
  1. Deep cross-realm coherence audit on every real-device capture:
     - UA <-> OS <-> navigator.platform <-> Sec-CH-UA Client Hints <-> version parity
     - GPU WebGL unmaskedVendor/unmaskedRenderer <-> WebGPU adapter vendor/backend <-> OS
     - OS font allowlist, zero cross-OS font leakage, systemUiFont, text metrics
     - IANA timezone <-> Intl locale/languages/collator <-> flat/nested parity
     - Screen geometry, scrollbar, touch points, and TLS/JA4 profile
     - Corpus uniqueness (distinct capture_id) and multi-OS coverage
  2. Adversarial leak mutation simulation:
     - Injects synthetic cross-realm contradictions (UA swap, GPU swap, cross-OS font
       injection, invalid IANA timezone, Client Hints mismatch, WebGPU backend leak,
       impossible viewport geometry) into every capture and verifies 100% detection
       by the cross-realm checker and native C++20 `libprism_engine.so`.
  3. Subprocess invocation of `tools/capture/validate_capture_corpus.py` verifying
     clean exit code 0 and `10/10 PASS`.
"""

from __future__ import annotations

import copy
import ctypes
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

CAPTURE_DIR = Path(__file__).resolve().parent
REPO_ROOT = CAPTURE_DIR.parent.parent
SAMPLES_DIR = CAPTURE_DIR / "samples"
VALIDATOR_SCRIPT = CAPTURE_DIR / "validate_capture_corpus.py"
LIB_PATH = REPO_ROOT / "engine" / "ffi" / "libprism_engine.so"

EXPECTED_CORPUS_SIZE = 10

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

ARCH_TO_CH_ARCH: dict[str, str] = {
    "x86_64": "x86",
    "arm64": "arm",
}

CHROME_MAJOR_RE = re.compile(r"Chrome/(\d+)\.")


class NativeEngineBridge:
    """Direct ctypes bridge to native C++20 `libprism_engine.so` validation gates."""

    def __init__(self, lib_path: Path) -> None:
        if not lib_path.is_file():
            raise FileNotFoundError(f"Native C++20 library missing: {lib_path}")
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

    def webgl_ok(self, os_family: str, renderer: str) -> bool:
        return (
            int(
                self._lib.prism_webgl_validate_pair(
                    os_family.encode("utf-8"), renderer.encode("utf-8")
                )
            )
            == 1
        )

    def ua_ok(self, os_family: str, user_agent: str) -> bool:
        return (
            int(
                self._lib.prism_ua_validate_coherence(
                    os_family.encode("utf-8"), user_agent.encode("utf-8")
                )
            )
            == 1
        )

    def font_ok(self, os_family: str, font_name: str) -> bool:
        return (
            int(
                self._lib.prism_fonts_verify_os_allowlist(
                    os_family.encode("utf-8"), font_name.encode("utf-8")
                )
            )
            == 1
        )

    def timezone_ok(self, tz_name: str) -> bool:
        return int(self._lib.prism_timezone_validate_iana(tz_name.encode("utf-8"))) == 1

    def screen_ok(self, width: int, height: int, dpr: float) -> bool:
        return int(self._lib.prism_screen_validate_geometry(width, height, dpr)) == 1

    def tls_ok(self, os_family: str) -> bool:
        return int(self._lib.prism_tls_validate_ja4_profile(os_family.encode("utf-8"))) == 1


def detect_cross_realm_leaks(data: dict[str, Any], engine: NativeEngineBridge) -> list[str]:
    """Return a list of all detected cross-realm leaks for a capture dict."""
    leaks: list[str] = []

    os_family = str(data.get("os_family", "")).lower()
    platform_str = str(data.get("platform", ""))
    arch = str(data.get("architecture", ""))
    ua = str(data.get("user_agent", ""))
    ch = data.get("client_hints", {})
    screen = data.get("screen_and_chrome", {})
    webgl = data.get("webgl_parameters", {})
    webgpu = data.get("webgpu_adapter", {})
    fonts = data.get("fonts_inventory", {})
    intl = data.get("intl_and_timezone", {})
    tls = data.get("tls_and_http2", {})

    # 1. UA / OS / Platform / Client Hints coherence
    if not engine.ua_ok(os_family, ua):
        leaks.append(f"UA-OS leak: native engine rejected ({os_family}, {ua!r})")
    if platform_str not in OS_EXPECTED_PLATFORM.get(os_family, set()):
        leaks.append(f"Platform-OS leak: platform={platform_str!r} vs os_family={os_family!r}")
    if ch.get("platform") != OS_EXPECTED_CH_PLATFORM.get(os_family):
        leaks.append(
            f"ClientHints-OS leak: ch.platform={ch.get('platform')!r} vs os_family={os_family!r}"
        )
    expected_mobile = os_family == "android"
    if bool(ch.get("mobile")) != expected_mobile:
        leaks.append(
            f"Mobile-flag leak: ch.mobile={ch.get('mobile')!r} vs os_family={os_family!r}"
        )
    if arch in ARCH_TO_CH_ARCH and ch.get("architecture") != ARCH_TO_CH_ARCH[arch]:
        leaks.append(
            f"Arch-ClientHints leak: architecture={arch!r} vs ch.architecture={ch.get('architecture')!r}"
        )

    ua_major_match = CHROME_MAJOR_RE.search(ua)
    if not ua_major_match:
        leaks.append("UA-version leak: Chrome/<major> missing from user_agent")
    else:
        ua_major = ua_major_match.group(1)
        brand_versions = {
            b.get("brand"): str(b.get("version", "")) for b in ch.get("brands", [])
        }
        full_versions = {
            b.get("brand"): str(b.get("version", "")) for b in ch.get("fullVersionList", [])
        }
        if brand_versions.get("Chromium") != ua_major:
            leaks.append(
                f"UA-CH major leak: UA Chrome/{ua_major} vs brands Chromium/{brand_versions.get('Chromium')}"
            )
        if not full_versions.get("Chromium", "").startswith(f"{ua_major}."):
            leaks.append(
                f"UA-CH fullVersion leak: UA Chrome/{ua_major} vs fullVersionList Chromium/{full_versions.get('Chromium')}"
            )

    if expected_mobile:
        model = str(ch.get("model", ""))
        if not model or model not in ua:
            leaks.append(f"Android model leak: ch.model={model!r} absent from mobile UA")
        if "Mobile" not in ua:
            leaks.append("Android UA leak: 'Mobile' token missing")

    # 2. GPU / WebGL / WebGPU coherence
    renderer = str(webgl.get("unmaskedRenderer", ""))
    vendor_str = str(webgl.get("unmaskedVendor", ""))
    webgpu_vendor = str(webgpu.get("vendor", "")).lower()
    webgpu_backend = str(webgpu.get("backend", "")).lower()

    if data.get("gpu_renderer") != renderer:
        leaks.append("Flat/nested GPU renderer mismatch")
    if not engine.webgl_ok(os_family, renderer):
        leaks.append(f"GPU-OS leak: native engine rejected ({os_family}, {renderer!r})")
    if webgpu_backend not in OS_EXPECTED_WEBGPU_BACKENDS.get(os_family, set()):
        leaks.append(
            f"WebGPU-OS leak: backend={webgpu_backend!r} incoherent with os_family={os_family!r}"
        )
    if webgpu_vendor and webgpu_vendor not in vendor_str.lower() and webgpu_vendor not in renderer.lower():
        leaks.append(
            f"WebGL-WebGPU vendor leak: webgpu.vendor={webgpu_vendor!r} not reflected in "
            f"webgl ({vendor_str!r} / {renderer!r})"
        )

    # 3. Font inventory coherence
    installed_fonts = list(fonts.get("installedFonts", []))
    system_ui_font = str(fonts.get("systemUiFont", ""))
    if list(data.get("system_fonts", [])) != installed_fonts:
        leaks.append("Flat/nested system_fonts mismatch")
    font_set = set(installed_fonts)
    missing_anchors = OS_REQUIRED_FONTS.get(os_family, set()) - font_set
    if missing_anchors:
        leaks.append(f"Font anchor leak: missing {sorted(missing_anchors)} for {os_family}")
    forbidden_found = OS_FORBIDDEN_FONTS.get(os_family, set()) & font_set
    if forbidden_found:
        leaks.append(f"Cross-OS font leak: forbidden {sorted(forbidden_found)} present in {os_family}")
    if system_ui_font not in font_set:
        leaks.append(f"systemUiFont leak: {system_ui_font!r} not in installedFonts")
    disallowed = [f for f in installed_fonts if not engine.font_ok(os_family, f)]
    if disallowed:
        leaks.append(f"Native font allowlist leak for {os_family}: {disallowed}")

    # 4. Timezone / Locale / Intl coherence
    tz = str(intl.get("timezone", ""))
    locale = str(intl.get("locale", ""))
    languages = list(intl.get("languages", []))
    collator_locale = str(intl.get("collator", {}).get("locale", ""))
    if data.get("timezone") != tz:
        leaks.append("Flat/nested timezone mismatch")
    if data.get("locale") != locale:
        leaks.append("Flat/nested locale mismatch")
    if not engine.timezone_ok(tz):
        leaks.append(f"Timezone leak: native engine rejected IANA timezone {tz!r}")
    if locale not in languages:
        leaks.append(f"Locale-languages leak: {locale!r} not in {languages!r}")
    if collator_locale != locale:
        leaks.append(f"Intl collator leak: collator.locale={collator_locale!r} vs locale={locale!r}")

    # 5. Screen / Chrome / Touch / TLS coherence
    width = int(screen.get("width", 0))
    height = int(screen.get("height", 0))
    avail_w = int(screen.get("availWidth", 0))
    avail_h = int(screen.get("availHeight", 0))
    outer_w = int(screen.get("outerWidth", 0))
    outer_h = int(screen.get("outerHeight", 0))
    inner_w = int(screen.get("innerWidth", 0))
    inner_h = int(screen.get("innerHeight", 0))
    dpr = float(screen.get("dpr", 0.0))

    if not engine.screen_ok(width, height, dpr):
        leaks.append(f"Screen geometry leak: native engine rejected {width}x{height}@{dpr}")
    if not (0 < inner_w <= outer_w <= avail_w <= width):
        leaks.append(
            f"Viewport width hierarchy leak: inner={inner_w}, outer={outer_w}, avail={avail_w}, width={width}"
        )
    if not (0 < inner_h <= outer_h <= avail_h <= height):
        leaks.append(
            f"Viewport height hierarchy leak: inner={inner_h}, outer={outer_h}, avail={avail_h}, height={height}"
        )
    if expected_mobile and int(screen.get("maxTouchPoints", 0)) < 1:
        leaks.append("TouchPoints leak: mobile device reports maxTouchPoints < 1")
    if not expected_mobile and int(screen.get("maxTouchPoints", 0)) != 0:
        leaks.append("TouchPoints leak: desktop device reports non-zero maxTouchPoints")
    if not engine.tls_ok(os_family):
        leaks.append(f"TLS JA4 leak: native engine rejected os_family={os_family!r}")
    if not tls.get("ja4Profile") or "h2" not in tls.get("alpn", []):
        leaks.append("TLS/ALPN leak: missing ja4Profile or h2 ALPN")

    return leaks


def build_adversarial_mutations(sample: dict[str, Any]) -> list[tuple[str, dict[str, Any]]]:
    """Generate 6 targeted cross-realm leak mutations for a given real-device capture."""
    os_family = str(sample["os_family"]).lower()
    mutations: list[tuple[str, dict[str, Any]]] = []

    # Mutation 1: Cross-OS User-Agent spoof
    m_ua = copy.deepcopy(sample)
    if os_family == "windows":
        m_ua["user_agent"] = (
            "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) "
            "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36"
        )
    else:
        m_ua["user_agent"] = (
            "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
            "AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36"
        )
    mutations.append(("ua-os-spoof", m_ua))

    # Mutation 2: Cross-OS GPU renderer spoof
    m_gpu = copy.deepcopy(sample)
    if os_family == "macos":
        bad_gpu = "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)"
    else:
        bad_gpu = "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)"
    m_gpu["gpu_renderer"] = bad_gpu
    m_gpu["webgl_parameters"]["unmaskedRenderer"] = bad_gpu
    mutations.append(("gpu-os-spoof", m_gpu))

    # Mutation 3: Cross-OS font injection leak
    m_font = copy.deepcopy(sample)
    bad_font = "SF Pro" if os_family != "macos" else "Segoe UI"
    m_font["system_fonts"].append(bad_font)
    m_font["fonts_inventory"]["installedFonts"].append(bad_font)
    mutations.append(("cross-os-font-leak", m_font))

    # Mutation 4: Invalid IANA timezone spoof
    m_tz = copy.deepcopy(sample)
    m_tz["timezone"] = "Mars/Olympus_Mons"
    m_tz["intl_and_timezone"]["timezone"] = "Mars/Olympus_Mons"
    mutations.append(("invalid-iana-timezone", m_tz))

    # Mutation 5: Client Hints platform / WebGPU backend mismatch
    m_ch = copy.deepcopy(sample)
    m_ch["client_hints"]["platform"] = "macOS" if os_family != "macos" else "Windows"
    m_ch["webgpu_adapter"]["backend"] = "metal" if os_family != "macos" else "d3d12"
    mutations.append(("client-hints-webgpu-mismatch", m_ch))

    # Mutation 6: Impossible viewport geometry (innerHeight > height)
    m_screen = copy.deepcopy(sample)
    m_screen["screen_and_chrome"]["innerHeight"] = int(m_screen["screen_and_chrome"]["height"]) + 200
    mutations.append(("viewport-geometry-leak", m_screen))

    return mutations


def run_corpus_validator_gate() -> tuple[bool, str]:
    """Run `tools/capture/validate_capture_corpus.py` and verify 10/10 PASS."""
    proc = subprocess.run(
        [sys.executable, str(VALIDATOR_SCRIPT)],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        check=False,
    )
    combined = (proc.stdout + ("\n" + proc.stderr if proc.stderr else "")).strip()
    ok = proc.returncode == 0 and f"Result: {EXPECTED_CORPUS_SIZE}/{EXPECTED_CORPUS_SIZE} PASS" in proc.stdout
    return ok, combined


def main() -> int:
    engine = NativeEngineBridge(LIB_PATH)
    sample_files = sorted(SAMPLES_DIR.glob("*.json"))
    if len(sample_files) != EXPECTED_CORPUS_SIZE:
        print(
            f"ERROR: Expected {EXPECTED_CORPUS_SIZE} captures in {SAMPLES_DIR}, found {len(sample_files)}",
            file=sys.stderr,
        )
        return 1

    print(
        f"Prism Adversarial Cross-Realm Leak Simulator "
        f"(native libprism_engine {engine.version}, corpus={len(sample_files)})"
    )

    # Stage 1: Clean real-device capture coherence audit
    clean_passed = 0
    seen_ids: set[str] = set()
    seen_os: set[str] = set()
    loaded_samples: list[tuple[Path, dict[str, Any]]] = []

    for path in sample_files:
        data = json.loads(path.read_text(encoding="utf-8"))
        loaded_samples.append((path, data))
        capture_id = str(data.get("capture_id", ""))
        os_family = str(data.get("os_family", "")).lower()
        seen_os.add(os_family)

        leaks = detect_cross_realm_leaks(data, engine)
        if capture_id in seen_ids:
            leaks.append(f"Duplicate capture_id: {capture_id!r}")
        seen_ids.add(capture_id)

        if leaks:
            print(f"  [FAIL] {path.name}")
            for leak in leaks:
                print(f"         - {leak}")
        else:
            clean_passed += 1
            print(
                f"  [PASS] {path.name} "
                f"(id={capture_id}, os={os_family}, tz={data['intl_and_timezone']['timezone']}, "
                f"locale={data['intl_and_timezone']['locale']})"
            )

    expected_os_families = {"windows", "macos", "linux", "android"}
    missing_os = expected_os_families - seen_os
    if missing_os:
        print(f"  [FAIL] Corpus missing OS families: {sorted(missing_os)}")

    # Stage 2: Adversarial leak mutation simulation across all 10 captures
    total_mutations = 0
    caught_mutations = 0
    missed_mutations: list[str] = []

    for path, sample in loaded_samples:
        for label, mutated in build_adversarial_mutations(sample):
            total_mutations += 1
            detected = detect_cross_realm_leaks(mutated, engine)
            if detected:
                caught_mutations += 1
            else:
                missed_mutations.append(f"{path.name}::{label}")

    if missed_mutations:
        print(
            f"  [FAIL] Adversarial mutation detection: "
            f"{caught_mutations}/{total_mutations} caught (missed: {missed_mutations})"
        )
    else:
        print(
            f"  [PASS] Adversarial mutation simulation: "
            f"{caught_mutations}/{total_mutations} cross-realm leak mutations caught (100%)"
        )

    # Stage 3: Official corpus validator gate
    validator_ok, validator_output = run_corpus_validator_gate()
    print("\n--- validate_capture_corpus.py output ---")
    print(validator_output)
    print("--- end validate_capture_corpus.py ---")

    all_ok = (
        clean_passed == EXPECTED_CORPUS_SIZE
        and not missing_os
        and caught_mutations == total_mutations
        and validator_ok
    )
    print(
        f"\nAdversarial Leak Sim Summary: "
        f"captures={clean_passed}/{EXPECTED_CORPUS_SIZE}, "
        f"mutations_caught={caught_mutations}/{total_mutations}, "
        f"corpus_validator={'PASS' if validator_ok else 'FAIL'}"
    )
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
