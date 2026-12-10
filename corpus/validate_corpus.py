#!/usr/bin/env python3
"""Prism Browser v0.0.1-alpha-b12 — Hardware Anchor Corpus Validator (44 Anchors, 0 Contradictions)."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

# ---------------------------------------------------------------------------
# Self-contained fingerprint coherence detector.
#
# A hardware anchor describes one coherent machine: OS family, navigator.platform,
# User-Agent, Client Hints, WebGL/WebGPU identity, font inventory, touch support,
# locale/timezone and the TLS JA4 profile must all agree with each other.  Any
# pair that disagrees is a fingerprint contradiction that a site could use to
# detect a spoofing browser, so the corpus validator rejects it.
# ---------------------------------------------------------------------------

_KNOWN_OS = ("windows", "macos", "linux", "android")

# navigator.platform prefix expected for each OS family.
_PLATFORM_PREFIX = {
    "windows": ("win32", "win64"),
    "macos": ("macintel", "macppc", "macarm"),
    "linux": ("linux",),
    "android": ("linux",),
}

# navigator.userAgentData.platform / Sec-CH-UA-Platform token (unquoted, lower).
_CH_PLATFORM = {
    "windows": "windows",
    "macos": "macos",
    "linux": "linux",
    "android": "android",
}

# Strong, OS-exclusive font signatures. Overlapping families (Arial, Times,
# Noto Sans, ...) are deliberately excluded so cross-OS fonts never trip the
# foreign-font check.
_FONT_SIGNATURES = {
    "windows": {"segoe ui", "calibri", "consolas", "tahoma", "verdana"},
    "macos": {"san francisco", "menlo", "geneva", "avenir", "helvetica neue"},
    "linux": {"dejavu sans", "dejavu sans mono", "liberation sans", "ubuntu"},
    "android": {"roboto", "droid sans mono", "noto color emoji", "noto serif"},
}

# Graphics backend values that are physically valid per OS.
_ALLOWED_BACKENDS = {
    "windows": {"d3d11", "d3d12", "vulkan", "opengl"},
    "macos": {"metal", "opengl"},
    "linux": {"vulkan", "opengl"},
    "android": {"vulkan", "opengl"},
}

# UA substring that must be present for each OS family.
_UA_TOKEN = {
    "windows": ("windows nt",),
    "macos": ("macintosh", "mac os x"),
    "linux": ("linux", "x11"),
    "android": ("android",),
}

_CHROME_UA_RE = re.compile(r"Chrome/(\d+)\.")
_CHROME_CH_RE = re.compile(r'"Chromium"\s*;\s*v="(\d+)"')
_ANDROID_UA_RE = re.compile(r"Android\s+(\d+)")


def _norm(value: object) -> str:
    return str(value).strip().lower()


def _unquote(value: object) -> str:
    return _norm(value).strip('"')


def _clean_list(value: object) -> list[str]:
    if not isinstance(value, (list, tuple)):
        return []
    return [str(item) for item in value]


def _major_version_from_ua(user_agent: str) -> str | None:
    match = _CHROME_UA_RE.search(user_agent)
    return match.group(1) if match else None


def _major_version_from_ch(sec_ch_ua: str) -> str | None:
    match = _CHROME_CH_RE.search(sec_ch_ua)
    return match.group(1) if match else None


def detect_fingerprint_contradictions(
    anchor: dict, has_proxy: bool = True
) -> list[str]:
    """Return a list of human-readable OS-coherence contradictions.

    An empty list means the anchor is internally consistent. ``has_proxy``
    documents whether the anchor will be served through the Prism relay (all
    corpus anchors are), and is kept in the signature for API compatibility.
    """

    issues: list[str] = []

    def add(message: str) -> None:
        issues.append(message)

    os_family = _norm(anchor.get("os_family"))
    if os_family not in _KNOWN_OS:
        add(f"unknown or missing os_family: {anchor.get('os_family')!r}")
        return issues

    client_hints = anchor.get("client_hints")
    if not isinstance(client_hints, dict):
        client_hints = {}

    platform = str(anchor.get("platform", ""))
    user_agent = str(anchor.get("user_agent", ""))
    sec_ch_ua = str(anchor.get("sec_ch_ua", ""))
    sec_ch_ua_platform = _unquote(
        anchor.get("sec_ch_ua_platform", client_hints.get("sec_ch_ua_platform", ""))
    )
    sec_ch_ua_platform_version = _unquote(
        anchor.get(
            "sec_ch_ua_platform_version",
            client_hints.get("sec_ch_ua_platform_version", ""),
        )
    )
    os_version = _unquote(anchor.get("os_version", ""))
    architecture = _norm(anchor.get("architecture", ""))
    bitness = _norm(anchor.get("bitness", ""))

    # 1. navigator.platform must match the declared OS family.
    prefixes = _PLATFORM_PREFIX[os_family]
    if not any(platform.lower().startswith(prefix) for prefix in prefixes):
        add(
            f"platform {platform!r} is inconsistent with os_family {os_family!r}"
        )

    # 2. Client Hints platform token must match the OS family, on both the flat
    #    and nested representations.
    expected_ch_platform = _CH_PLATFORM[os_family]
    if sec_ch_ua_platform and sec_ch_ua_platform != expected_ch_platform:
        add(
            f"sec_ch_ua_platform {sec_ch_ua_platform!r} contradicts "
            f"os_family {os_family!r}"
        )
    nested_ch_platform = _unquote(client_hints.get("sec_ch_ua_platform", ""))
    if nested_ch_platform and nested_ch_platform != expected_ch_platform:
        add(
            f"client_hints.sec_ch_ua_platform {nested_ch_platform!r} contradicts "
            f"os_family {os_family!r}"
        )

    # 3. OS version and platform version (Client Hints) must agree when present.
    if (
        os_version
        and sec_ch_ua_platform_version
        and os_version != sec_ch_ua_platform_version
    ):
        add(
            f"sec_ch_ua_platform_version {sec_ch_ua_platform_version!r} does not "
            f"match os_version {os_version!r}"
        )

    # 4. User-Agent must advertise the declared OS.
    ua_lower = user_agent.lower()
    if not any(token in ua_lower for token in _UA_TOKEN[os_family]):
        add(
            f"user_agent is missing a {os_family!r} marker "
            f"({', '.join(_UA_TOKEN[os_family])})"
        )
    if os_family == "android" and "android" not in ua_lower:
        add("android anchor user_agent is missing the 'Android' token")
    if os_family == "linux" and "android" in ua_lower:
        add("linux anchor user_agent advertises Android")

    # 5. Mobile hint / touch capability must agree with the form factor.
    expected_mobile = "1" if os_family == "android" else "0"
    ch_mobile = _unquote(client_hints.get("sec_ch_ua_mobile", ""))
    ch_mobile = ch_mobile.lstrip("?")
    if ch_mobile and ch_mobile != expected_mobile:
        add(
            f"client_hints.sec_ch_ua_mobile {ch_mobile!r} contradicts "
            f"os_family {os_family!r} (expected {expected_mobile!r})"
        )
    if "mobile" in ua_lower and os_family != "android":
        add("desktop anchor user_agent advertises a 'Mobile' browser")
    if os_family == "android" and "mobile" not in ua_lower:
        add("android anchor user_agent is missing the 'Mobile' browser token")

    max_touch = anchor.get("max_touch_points")
    if isinstance(max_touch, (int, float)) and not isinstance(max_touch, bool):
        if os_family == "android" and max_touch < 1:
            add("android anchor reports no touch points")
        if os_family != "android" and max_touch != 0:
            add(
                f"{os_family} desktop anchor reports {max_touch} touch points"
            )

    # 6. Architecture / bitness coherence across UA-CH, WebGPU and JA4.
    ch_arch = _unquote(client_hints.get("sec_ch_ua_arch", ""))
    if ch_arch and architecture and ch_arch != architecture:
        add(
            f"client_hints.sec_ch_ua_arch {ch_arch!r} contradicts "
            f"architecture {architecture!r}"
        )
    ch_bitness = _unquote(client_hints.get("sec_ch_ua_bitness", ""))
    if bitness and ch_bitness and ch_bitness != bitness:
        add(
            f"client_hints.sec_ch_ua_bitness {ch_bitness!r} contradicts "
            f"bitness {bitness!r}"
        )
    if architecture not in ("x86", "arm"):
        add(f"unknown architecture: {architecture!r}")
    if bitness and bitness not in ("32", "64"):
        add(f"invalid bitness: {bitness!r}")

    webgpu = anchor.get("webgpu_adapter")
    if isinstance(webgpu, dict):
        gpu_arch = _norm(webgpu.get("architecture", ""))
        if gpu_arch and architecture and gpu_arch != architecture:
            add(
                f"webgpu_adapter.architecture {gpu_arch!r} contradicts "
                f"architecture {architecture!r}"
            )

    # 7. Graphics backend must be physically valid for the OS and must match the
    #    WebGPU adapter backend.
    backend = _norm(anchor.get("graphics_backend", ""))
    if backend and backend not in _ALLOWED_BACKENDS[os_family]:
        add(
            f"graphics_backend {backend!r} is not valid for os_family "
            f"{os_family!r}"
        )
    if isinstance(webgpu, dict):
        adapter_backend = _norm(webgpu.get("backend", ""))
        if adapter_backend and backend and adapter_backend != backend:
            add(
                f"webgpu_adapter.backend {adapter_backend!r} contradicts "
                f"graphics_backend {backend!r}"
            )

    # 8. WebGL identity must be present (empty vendor/renderer is a giveaway).
    if not str(anchor.get("webgl_vendor", "")).strip():
        add("webgl_vendor is empty")
    if not str(anchor.get("webgl_renderer", "")).strip():
        add("webgl_renderer is empty")

    # 9. Font inventory must contain the OS signature and no foreign signatures.
    fonts = _clean_list(anchor.get("fonts"))
    font_set = {font.lower() for font in fonts}
    if not fonts:
        add("font inventory is empty")
    own = _FONT_SIGNATURES[os_family]
    if own and not (font_set & own):
        add(
            f"font inventory has no {os_family!r} signature font "
            f"(expected one of {sorted(own)})"
        )
    for other_os, other_fonts in _FONT_SIGNATURES.items():
        if other_os == os_family:
            continue
        foreign = font_set & other_fonts
        if foreign:
            add(
                f"font inventory contains {other_os!r}-exclusive fonts on a "
                f"{os_family!r} anchor: {sorted(foreign)}"
            )

    # 10. Locale / languages coherence.
    languages = _clean_list(anchor.get("languages"))
    locale = str(anchor.get("locale", "")).strip()
    if not locale:
        add("locale is empty")
    elif languages and locale.lower() != languages[0].lower():
        add(
            f"locale {locale!r} does not match primary language "
            f"{languages[0]!r}"
        )
    if not languages:
        add("languages list is empty")

    # 11. Timezone must be an IANA Area/Location name.
    timezone = str(anchor.get("timezone", "")).strip()
    if not timezone or "/" not in timezone:
        add(f"timezone {timezone!r} is not an IANA Area/Location zone")

    # 12. Render metrics must be positive and finite.
    dpr = anchor.get("dpr")
    if not isinstance(dpr, (int, float)) or isinstance(dpr, bool) or dpr <= 0:
        add(f"dpr is not a positive number: {dpr!r}")
    for key in ("screen_width", "screen_height"):
        value = anchor.get(key)
        if not isinstance(value, (int, float)) or isinstance(value, bool) or value <= 0:
            add(f"{key} is not a positive number: {value!r}")
    for key in ("cpu_cores", "device_memory_gb"):
        value = anchor.get(key)
        if not isinstance(value, int) or isinstance(value, bool) or value < 1:
            add(f"{key} is not a positive integer: {value!r}")

    # 13. Audio sample rate must be a real hardware rate and agree with the
    #     nested audio fingerprint block.
    sample_rate = anchor.get("audio_sample_rate")
    audio_fp = anchor.get("audio_fingerprint")
    if isinstance(sample_rate, int) and sample_rate not in (44100, 48000):
        add(f"audio_sample_rate {sample_rate!r} is not a standard rate")
    if isinstance(audio_fp, dict):
        fp_rate = audio_fp.get("sample_rate")
        if isinstance(fp_rate, int) and isinstance(sample_rate, int):
            if fp_rate != sample_rate:
                add(
                    f"audio_fingerprint.sample_rate {fp_rate!r} contradicts "
                    f"audio_sample_rate {sample_rate!r}"
                )

    # 14. TLS JA4 profile must encode the same OS family and CPU architecture.
    ja4 = _norm(anchor.get("tls_ja4_profile", ""))
    if not ja4:
        add("tls_ja4_profile is empty")
    else:
        if os_family not in ja4:
            add(
                f"tls_ja4_profile {ja4!r} does not encode os_family "
                f"{os_family!r}"
            )
        arch_token = "arm" if architecture == "arm" else "x86"
        if architecture and arch_token not in ja4:
            add(
                f"tls_ja4_profile {ja4!r} does not encode architecture "
                f"{architecture!r}"
            )

    # 15. Chrome major version must agree between UA and Client Hints.
    ua_major = _major_version_from_ua(user_agent)
    ch_major = _major_version_from_ch(sec_ch_ua)
    if ua_major and ch_major and ua_major != ch_major:
        add(
            f"UA Chrome major {ua_major!r} contradicts Sec-CH-UA Chrome major "
            f"{ch_major!r}"
        )

    # 16. Proxy relay anchors must not leak real direct UDP (WebRTC).
    if has_proxy:
        webrtc_policy = _norm(anchor.get("webrtc_policy", ""))
        if webrtc_policy and webrtc_policy != "disable_non_proxied_udp":
            add(
                f"webrtc_policy {webrtc_policy!r} leaks non-proxied UDP for a "
                "proxied anchor"
            )

    # 17. Native enforcement must be on for every shipped anchor.
    if anchor.get("native_cpp_enforcement") is not True:
        add("native_cpp_enforcement must be true")

    return issues


def validate_corpus(anchors_dir: Path | None = None) -> dict:
    target_dir = anchors_dir or (Path(__file__).resolve().parent / "anchors")
    files = sorted(target_dir.glob("*.json"))
    results = []
    total_issues = 0
    for f in files:
        data = json.loads(f.read_text(encoding="utf-8"))
        issues = detect_fingerprint_contradictions(data, has_proxy=True)
        total_issues += len(issues)
        results.append({"file": f.name, "anchor_id": data.get("anchor_id"), "issues": issues})
    return {"checked": len(files), "total_issues": total_issues, "valid": len(files) >= 44 and total_issues == 0, "results": results}


if __name__ == "__main__":
    rep = validate_corpus()
    print(json.dumps({"checked": rep["checked"], "total_issues": rep["total_issues"], "valid": rep["valid"]}, indent=2))
    if not rep["valid"]:
        for result in rep["results"]:
            if result["issues"]:
                print(f"{result['file']}: {result['issues']}", file=sys.stderr)
    raise SystemExit(0 if rep["valid"] else 1)
