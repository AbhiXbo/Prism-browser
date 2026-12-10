# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser — Mobile Companion Client & Architecture Contract Tests.

Stdlib-only Python 3 unittest suite verifying:
  1. Android Kotlin (`PrismDaemonCompanionClient.kt`) and iOS Swift
     (`PrismDaemonCompanionClient.swift`) companion clients exist, are
     non-empty, have balanced braces/delimiters, and reference the exact
     `prismd` HTTP API endpoints (`/api/v1/health`, `/api/v1/profiles`,
     `/api/v1/captures`, `/api/v1/profiles/export-encrypted`).
  2. The iOS Swift companion client and `docs/MOBILE_ARCHITECTURE.md` honestly
     document Apple's WebKit restriction and companion-only iOS scope.
  3. Zero forbidden clean-room / compliance terms across `app/android/`,
     `app/ios/`, and `docs/MOBILE_ARCHITECTURE.md`.
"""

from __future__ import annotations

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parent.parent.parent
ANDROID_DIR = ROOT / "app" / "android"
IOS_DIR = ROOT / "app" / "ios"
ANDROID_CLIENT = (
    ANDROID_DIR
    / "app"
    / "src"
    / "main"
    / "kotlin"
    / "org"
    / "prismbrowser"
    / "studio"
    / "PrismDaemonCompanionClient.kt"
)
IOS_CLIENT = IOS_DIR / "Runner" / "PrismDaemonCompanionClient.swift"
MOBILE_ARCH_DOC = ROOT / "docs" / "MOBILE_ARCHITECTURE.md"

REQUIRED_PRISMD_ENDPOINTS: tuple[str, ...] = (
    "/api/v1/health",
    "/api/v1/profiles",
    "/api/v1/captures",
    "/api/v1/profiles/export-encrypted",
)

REQUIRED_PRIVACY_GUARD_ENDPOINTS: tuple[tuple[str, str], ...] = (
    ("getSvcbGreaseGuard", "/api/v1/privacy/svcb-grease-guard"),
    ("getBroadcastClipboardGuard", "/api/v1/privacy/broadcast-clipboard-guard"),
    ("getHttp2AlpnCoherence", "/api/v1/privacy/http2-alpn-coherence"),
    ("getPointerViewportGuard", "/api/v1/privacy/pointer-viewport-guard"),
    ("getVaultKeyRotationAudit", "/api/v1/privacy/vault-key-rotation-audit"),
    ("getRelayDnsLeakGuard", "/api/v1/privacy/relay-dns-leak-guard"),
    ("getTlsKeyshareWeblocksGuard", "/api/v1/privacy/tls-keyshare-weblocks-guard"),
    ("getResizeObserverTextAudit", "/api/v1/privacy/resize-observer-text-audit"),
    ("getPrivacySandboxFpiGuard", "/api/v1/privacy/privacy-sandbox-fpi-guard"),
    ("getLoafQuicDatagramAudit", "/api/v1/privacy/loaf-quic-datagram-audit"),
    ("getCssMediaFontSynthesisGuard", "/api/v1/privacy/css-media-font-synthesis-guard"),
    ("getWebrtcWasmGcAudit", "/api/v1/privacy/webrtc-wasm-gc-audit"),
    ("getSvgTlsRecordGuard", "/api/v1/privacy/svg-tls-record-guard"),
    ("getWebGpuSubgridFpiAudit", "/api/v1/privacy/webgpu-subgrid-fpi-audit"),
    ("getVaultPassphraseHygiene", "/api/v1/privacy/vault-passphrase-hygiene"),
    ("getRelayCircuitEntropyAudit", "/api/v1/privacy/relay-circuit-entropy-audit"),
    ("getCanvasTextMetricsGuard", "/api/v1/privacy/canvas-text-metrics-guard"),
    ("getHttp3QpackEntropyAudit", "/api/v1/privacy/http3-qpack-entropy-audit"),
    ("getWebAudioFftEntropyGuard", "/api/v1/privacy/webaudio-fft-entropy-guard"),
    ("getQuicTransportOrderAudit", "/api/v1/privacy/quic-transport-order-audit"),
    ("getWebGpuWorkgroupIsolationGuard", "/api/v1/privacy/webgpu-workgroup-isolation-guard"),
    ("getFpiTokensLocksAudit", "/api/v1/privacy/fpi-tokens-locks-audit"),
    ("getWebGpuStorageAlignmentGuard", "/api/v1/privacy/webgpu-storage-alignment-guard"),
    ("getFontsColrPaletteAudit", "/api/v1/privacy/fonts-colr-palette-audit"),
    ("getScrollTimelinePrivacyGuard", "/api/v1/privacy/scroll-timeline-privacy-guard"),
    ("getQuicUdpPayloadAudit", "/api/v1/privacy/quic-udp-payload-audit"),
    ("getWebGl2CanvasBlurGuard", "/api/v1/privacy/webgl2-canvas-blur-guard"),
    ("getQuicAckFpiAudit", "/api/v1/privacy/quic-ack-fpi-audit"),
    ("getWebGpuIceJitterGuard", "/api/v1/privacy/webgpu-ice-jitter-guard"),
    ("getQuicStreamFpiAudit", "/api/v1/privacy/quic-stream-fpi-audit"),
    ("getWebGpuSamplerAnisotropyGuard", "/api/v1/privacy/webgpu-sampler-anisotropy-guard"),
    ("getTlsKeyUpdateFpiAudit", "/api/v1/privacy/tls-key-update-fpi-audit"),
    ("getCanvasShadowBlurGuard", "/api/v1/privacy/canvas-shadow-blur-guard"),
    ("getQuicIdleFpiLocksAudit", "/api/v1/privacy/quic-idle-fpi-locks-audit"),
    ("getElementRenderTimingGuard", "/api/v1/privacy/element-render-timing-guard"),
    ("getHttp3PriorityFpiAudit", "/api/v1/privacy/http3-priority-fpi-audit"),
    ("getWebGl2UniformBlockGuard", "/api/v1/privacy/webgl2-uniform-block-guard"),
    ("getWasmMultiMemoryFpiAudit", "/api/v1/privacy/wasm-multi-memory-fpi-audit"),
)

EXPECTED_CONTRACT_PARITY_VERSION: str = "v0.1.0-alpha.88"
EXPECTED_PRIVACY_ENDPOINT_COUNT: int = 63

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


def _check_balanced_delimiters(
    source: str, *, allow_single_quoted_char: bool
) -> tuple[bool, int, int, list[str]]:
    """Verify balanced `{}` and `()` ignoring comments and string literals.

    Supports single-line `//` comments, nested `/* ... */` block comments
    (standard in both Kotlin and Swift), triple-quoted `\"\"\"...\"\"\"` strings,
    double-quoted `"..."` strings with backslash escapes, and optional Kotlin
    single-quoted character literals `'c'`.
    """
    stack: list[tuple[str, int]] = []
    errors: list[str] = []
    brace_open = 0
    brace_close = 0

    i = 0
    n = len(source)
    line = 1

    while i < n:
        ch = source[i]

        if ch == "\n":
            line += 1
            i += 1
            continue

        # Single-line comment
        if ch == "/" and i + 1 < n and source[i + 1] == "/":
            i += 2
            while i < n and source[i] != "\n":
                i += 1
            continue

        # Nested block comment (valid in both Kotlin and Swift)
        if ch == "/" and i + 1 < n and source[i + 1] == "*":
            depth = 1
            i += 2
            while i < n and depth > 0:
                if source[i] == "\n":
                    line += 1
                    i += 1
                elif source[i] == "/" and i + 1 < n and source[i + 1] == "*":
                    depth += 1
                    i += 2
                elif source[i] == "*" and i + 1 < n and source[i + 1] == "/":
                    depth -= 1
                    i += 2
                else:
                    i += 1
            if depth != 0:
                errors.append(f"Line {line}: unclosed block comment")
            continue

        # Triple-quoted string literal
        if ch == '"' and source[i : i + 3] == '"""':
            i += 3
            while i < n:
                if not allow_single_quoted_char and source[i] == "\\":
                    if i + 1 < n and source[i + 1] == "\n":
                        line += 1
                    i += 2
                    continue
                if source[i : i + 3] == '"""':
                    i += 3
                    break
                if source[i] == "\n":
                    line += 1
                i += 1
            continue

        # Double-quoted string literal
        if ch == '"':
            i += 1
            while i < n:
                if source[i] == "\\":
                    if i + 1 < n and source[i + 1] == "\n":
                        line += 1
                    i += 2
                    continue
                if source[i] == '"':
                    i += 1
                    break
                if source[i] == "\n":
                    line += 1
                i += 1
            continue

        # Kotlin single-quoted character literal
        if allow_single_quoted_char and ch == "'":
            i += 1
            while i < n:
                if source[i] == "\\":
                    i += 2
                    continue
                if source[i] == "'":
                    i += 1
                    break
                if source[i] == "\n":
                    line += 1
                    break
                i += 1
            continue

        if ch == "{":
            brace_open += 1
            stack.append(("{", line))
        elif ch == "}":
            brace_close += 1
            if not stack or stack[-1][0] != "{":
                errors.append(f"Line {line}: unmatched '}}'")
            else:
                stack.pop()
        elif ch == "(":
            stack.append(("(", line))
        elif ch == ")":
            if not stack or stack[-1][0] != "(":
                errors.append(f"Line {line}: unmatched ')'")
            else:
                stack.pop()

        i += 1

    for delim, open_line in stack:
        errors.append(f"Line {open_line}: unclosed '{delim}'")

    balanced = len(errors) == 0 and brace_open == brace_close and brace_open > 0
    return balanced, brace_open, brace_close, errors


class TestMobileCompanionContracts(unittest.TestCase):
    """Contract verification for Android/iOS prismd companions & mobile docs."""

    def test_01_android_companion_client_exists_balanced_and_endpoints(self) -> None:
        self.assertTrue(
            ANDROID_CLIENT.is_file(),
            f"Android companion client missing: {ANDROID_CLIENT}",
        )
        src = ANDROID_CLIENT.read_text(encoding="utf-8")
        self.assertGreater(len(src), 0, "Android companion client must be non-empty")
        self.assertIn("SPDX-License-Identifier: MIT OR Apache-2.0", src)
        self.assertIn("class PrismDaemonCompanionClient", src)

        balanced, brace_open, brace_close, errors = _check_balanced_delimiters(
            src, allow_single_quoted_char=True
        )
        self.assertTrue(
            balanced,
            f"Unbalanced delimiters in {ANDROID_CLIENT.name} "
            f"(open={brace_open}, close={brace_close}): {errors}",
        )
        self.assertEqual(brace_open, brace_close)
        self.assertGreater(brace_open, 0)

        for endpoint in REQUIRED_PRISMD_ENDPOINTS:
            self.assertIn(
                f'"{endpoint}"',
                src,
                f"Android companion client missing exact prismd endpoint {endpoint}",
            )

    def test_02_ios_companion_client_exists_balanced_and_endpoints(self) -> None:
        self.assertTrue(
            IOS_CLIENT.is_file(),
            f"iOS companion client missing: {IOS_CLIENT}",
        )
        src = IOS_CLIENT.read_text(encoding="utf-8")
        self.assertGreater(len(src), 0, "iOS companion client must be non-empty")
        self.assertIn("SPDX-License-Identifier: MIT OR Apache-2.0", src)
        self.assertIn("class PrismDaemonCompanionClient", src)

        balanced, brace_open, brace_close, errors = _check_balanced_delimiters(
            src, allow_single_quoted_char=False
        )
        self.assertTrue(
            balanced,
            f"Unbalanced delimiters in {IOS_CLIENT.name} "
            f"(open={brace_open}, close={brace_close}): {errors}",
        )
        self.assertEqual(brace_open, brace_close)
        self.assertGreater(brace_open, 0)

        for endpoint in REQUIRED_PRISMD_ENDPOINTS:
            self.assertIn(
                f'"{endpoint}"',
                src,
                f"iOS companion client missing exact prismd endpoint {endpoint}",
            )

    def test_03_ios_client_honestly_documents_apple_webkit_restriction(self) -> None:
        src = IOS_CLIENT.read_text(encoding="utf-8")
        lowered = src.lower()

        self.assertIn("webkit", lowered, "iOS client must document Apple WebKit")
        self.assertIn("wkwebview", lowered, "iOS client must reference WKWebView")
        self.assertIn(
            "2.5.6",
            src,
            "iOS client must reference Apple App Store Review Guidelines 2.5.6",
        )
        self.assertIn(
            "PrismIOSCompanionCapabilities",
            src,
            "iOS client must expose explicit capability descriptor",
        )
        self.assertRegex(
            src,
            r"webkitRestrictedPlatform\s*:\s*true",
            "iOS client must declare webkitRestrictedPlatform: true",
        )
        self.assertRegex(
            src,
            r"customCppBrowserEngineSupported\s*:\s*false",
            "iOS client must declare customCppBrowserEngineSupported: false",
        )
        self.assertRegex(
            src,
            r"jsFingerprintInjection\s*:\s*false",
            "iOS client must declare jsFingerprintInjection: false",
        )
        self.assertRegex(
            src,
            r'role\s*:\s*"[^"]*companion[^"]*"',
            "iOS client must declare a companion-only role",
        )

    def test_04_mobile_architecture_doc_honestly_documents_ios_webkit_restriction(
        self,
    ) -> None:
        self.assertTrue(
            MOBILE_ARCH_DOC.is_file(),
            f"Mobile architecture doc missing: {MOBILE_ARCH_DOC}",
        )
        doc = MOBILE_ARCH_DOC.read_text(encoding="utf-8")
        lowered = doc.lower()

        self.assertIn("MIT OR Apache-2.0", doc)
        self.assertIn("webkit", lowered, "MOBILE_ARCHITECTURE.md must document WebKit")
        self.assertIn(
            "wkwebview", lowered, "MOBILE_ARCHITECTURE.md must reference WKWebView"
        )
        self.assertIn(
            "2.5.6",
            doc,
            "MOBILE_ARCHITECTURE.md must reference App Store Review Guidelines 2.5.6",
        )
        self.assertIn(
            "companion",
            lowered,
            "MOBILE_ARCHITECTURE.md must document iOS companion-only scope",
        )
        self.assertIn(
            "customCppBrowserEngineSupported == false",
            doc,
            "MOBILE_ARCHITECTURE.md must document customCppBrowserEngineSupported == false",
        )
        self.assertIn(
            "webkitRestrictedPlatform == true",
            doc,
            "MOBILE_ARCHITECTURE.md must document webkitRestrictedPlatform == true",
        )
        for endpoint in REQUIRED_PRISMD_ENDPOINTS:
            self.assertIn(
                endpoint,
                doc,
                f"MOBILE_ARCHITECTURE.md missing prismd endpoint {endpoint}",
            )

    def test_05_zero_forbidden_compliance_terms_across_mobile_and_docs(self) -> None:
        self.assertTrue(ANDROID_DIR.is_dir(), "app/android directory missing")
        self.assertTrue(IOS_DIR.is_dir(), "app/ios directory missing")
        self.assertTrue(MOBILE_ARCH_DOC.is_file(), "docs/MOBILE_ARCHITECTURE.md missing")

        targets: list[Path] = []
        for base in (ANDROID_DIR, IOS_DIR):
            for path in sorted(base.rglob("*")):
                if path.is_file() and not _is_binary_file(path):
                    targets.append(path)
        targets.append(MOBILE_ARCH_DOC)

        self.assertGreaterEqual(
            len(targets),
            3,
            "Expected Android, iOS, and MOBILE_ARCHITECTURE.md files to be scanned",
        )
        self.assertIn(ANDROID_CLIENT, targets)
        self.assertIn(IOS_CLIENT, targets)

        forbidden_terms = _build_forbidden_compliance_terms()
        violations: list[tuple[str, str, str, int]] = []

        for path in targets:
            text = path.read_text(encoding="utf-8", errors="ignore")
            lowered = text.lower()
            rel = path.relative_to(ROOT).as_posix()
            for category, term in forbidden_terms:
                if term in lowered:
                    line_no = 0
                    for idx, line in enumerate(lowered.splitlines(), start=1):
                        if term in line:
                            line_no = idx
                            break
                    violations.append((rel, category, term, line_no))

        self.assertEqual(
            violations,
            [],
            msg=f"Forbidden compliance terms detected in mobile/docs scope: {violations}",
        )


    def test_06_privacy_guard_endpoints_parity_across_android_and_ios(self) -> None:
        android_src = ANDROID_CLIENT.read_text(encoding="utf-8")
        ios_src = IOS_CLIENT.read_text(encoding="utf-8")

        self.assertIn(
            EXPECTED_CONTRACT_PARITY_VERSION,
            android_src,
            f"Android companion client missing contract parity version {EXPECTED_CONTRACT_PARITY_VERSION}",
        )
        self.assertIn(
            EXPECTED_CONTRACT_PARITY_VERSION,
            ios_src,
            f"iOS companion client missing contract parity version {EXPECTED_CONTRACT_PARITY_VERSION}",
        )

        android_privacy_endpoints = sorted(set(re.findall(r'"(/api/v1/privacy/[^"]+)"', android_src)))
        ios_privacy_endpoints = sorted(set(re.findall(r'"(/api/v1/privacy/[^"]+)"', ios_src)))
        self.assertEqual(
            len(android_privacy_endpoints),
            EXPECTED_PRIVACY_ENDPOINT_COUNT,
            f"Expected {EXPECTED_PRIVACY_ENDPOINT_COUNT} unique privacy endpoints in Android companion client, got {len(android_privacy_endpoints)}",
        )
        self.assertEqual(
            len(ios_privacy_endpoints),
            EXPECTED_PRIVACY_ENDPOINT_COUNT,
            f"Expected {EXPECTED_PRIVACY_ENDPOINT_COUNT} unique privacy endpoints in iOS companion client, got {len(ios_privacy_endpoints)}",
        )
        self.assertEqual(
            android_privacy_endpoints,
            ios_privacy_endpoints,
            "Android and iOS companion clients must expose identical privacy endpoint sets",
        )

        for method_name, endpoint in REQUIRED_PRIVACY_GUARD_ENDPOINTS:
            self.assertIn(
                f'"{endpoint}"',
                android_src,
                f"Android companion client missing privacy guard endpoint {endpoint}",
            )
            self.assertIn(
                f"fun {method_name}(",
                android_src,
                f"Android companion client missing method {method_name}",
            )
            self.assertIn(
                f'"{endpoint}"',
                ios_src,
                f"iOS companion client missing privacy guard endpoint {endpoint}",
            )
            self.assertIn(
                f"func {method_name}(",
                ios_src,
                f"iOS companion client missing method {method_name}",
            )


if __name__ == "__main__":
    unittest.main(verbosity=2)
