#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser — Repository QA & Security Compliance Auditor.

Stdlib-only Python 3 audit tool that validates the entire
`prism-browser-v0.1.0-dev` repository and emits a structured JSON report:

  1. Governance files exist and are non-empty:
     AGENTS.md, GEMINI.md, LICENSE, SECURITY.md, CONTRIBUTING.md, README.md, VERSION.
  2. `app/web/` does NOT exist (no fake web browser target).
  3. Zero forbidden clean-room / compliance terms across all text files
     (skipping itself, the E2E compliance harness, and binary files), plus
     zero proprietary DRM/codec build flags in `engine/build/`.
  4. Balanced braces `{}` and parentheses `()` across all `app/lib/**/*.dart`
     files using a Dart-aware comment/string lexer and delimiter stack.
  5. Every `.github/workflows/*.yml` file is non-empty and defines valid
     top-level `name:` and `jobs:` keys.
  6. All 35 C++20 engine overlay `.cc` modules exist and are non-empty under
     `engine/src_overlay/prism/`.

Exit code: 0 on PASS, 1 on FAIL.
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import sys
from typing import Any

GOVERNANCE_FILES: tuple[str, ...] = (
    "AGENTS.md",
    "GEMINI.md",
    "LICENSE",
    "SECURITY.md",
    "CONTRIBUTING.md",
    "README.md",
    "VERSION",
)

EXPECTED_CPP20_OVERLAY_MODULES: tuple[str, ...] = (
    "engine/src_overlay/prism/audio/prism_audio_farbler.cc",
    "engine/src_overlay/prism/autofill_vault/prism_autofill_isolation.cc",
    "engine/src_overlay/prism/canvas/prism_canvas_farbler.cc",
    "engine/src_overlay/prism/clipboard/prism_clipboard_notifications.cc",
    "engine/src_overlay/prism/cursor_biometrics/prism_cursor_biometrics.cc",
    "engine/src_overlay/prism/fonts/prism_fonts_metrics.cc",
    "engine/src_overlay/prism/geolocation/prism_geolocation_coords.cc",
    "engine/src_overlay/prism/hardware_bus/prism_nfc_serial_midi_guard.cc",
    "engine/src_overlay/prism/intl/prism_intl_collator_locale.cc",
    "engine/src_overlay/prism/keyboard_css/prism_keyboard_css_color.cc",
    "engine/src_overlay/prism/math/prism_math_float_precision.cc",
    "engine/src_overlay/prism/media/prism_media_devices.cc",
    "engine/src_overlay/prism/peripheral/prism_usb_hid_bluetooth.cc",
    "engine/src_overlay/prism/plugins/prism_pdf_plugin_mime.cc",
    "engine/src_overlay/prism/profile_loader/prism_profile_loader.cc",
    "engine/src_overlay/prism/rects/prism_client_rects.cc",
    "engine/src_overlay/prism/screen/prism_screen_viewport.cc",
    "engine/src_overlay/prism/secondary/prism_battery_gamepad_speech.cc",
    "engine/src_overlay/prism/sensors/prism_sensor_permission_api.cc",
    "engine/src_overlay/prism/socks5_media_caps/prism_socks5_rfc1929_media_caps.cc",
    "engine/src_overlay/prism/speech/prism_speech_voices_synth.cc",
    "engine/src_overlay/prism/storage/prism_storage_quota.cc",
    "engine/src_overlay/prism/timezone/prism_timezone_icu.cc",
    "engine/src_overlay/prism/timing/prism_performance_timing.cc",
    "engine/src_overlay/prism/tls/prism_tls_ja4_profile.cc",
    "engine/src_overlay/prism/ua/prism_ua_metadata.cc",
    "engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.cc",
    "engine/src_overlay/prism/webauthn_fido2/prism_webauthn_fido2_guard.cc",
    "engine/src_overlay/prism/webcodecs/prism_webcodecs_hardware.cc",
    "engine/src_overlay/prism/webgl/prism_webgl_limits.cc",
    "engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.cc",
    "engine/src_overlay/prism/webgpu/prism_webgpu_adapter.cc",
    "engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.cc",
    "engine/src_overlay/prism/webrtc/prism_webrtc_sdp.cc",
    "engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.cc",
)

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
        ".lib",
        ".o",
        ".obj",
        ".pdf",
        ".png",
        ".pyc",
        ".pyo",
        ".so",
        ".tar",
        ".ttf",
        ".wasm",
        ".webp",
        ".woff",
        ".woff2",
        ".xz",
        ".zip",
    }
)

SKIP_DIR_PARTS: frozenset[str] = frozenset({".git", "__pycache__"})

# Compliance harness files that legitimately define forbidden-term assertion lists.
COMPLIANCE_HARNESS_RELPATHS: frozenset[str] = frozenset(
    {
        "tools/audit_repo_qa.py",
        "tools/tests/test_prismd_native_cpp20_e2e.py",
    }
)


def _build_forbidden_terms() -> tuple[tuple[str, str], ...]:
    """Construct forbidden clean-room/compliance terms dynamically.

    Dynamic construction ensures this script itself does not embed literal
    forbidden tokens that would trigger external clean-room scanners.
    """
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


def _build_forbidden_build_flag_patterns() -> tuple[tuple[str, re.Pattern[str]], ...]:
    """Regex patterns for forbidden proprietary DRM/codec flags in engine/build/."""
    return (
        ("proprietary_drm_flag", re.compile(r"enable_proprietary_drm\s*=\s*true", re.IGNORECASE)),
        ("proprietary_codecs_flag", re.compile(r"proprietary_codecs\s*=\s*true", re.IGNORECASE)),
        ("chrome_ffmpeg_branding", re.compile(r'ffmpeg_branding\s*=\s*"Chrome"', re.IGNORECASE)),
        ("eme_enable_flag", re.compile(r"--enable-eme\b", re.IGNORECASE)),
        ("moz_eme_flag", re.compile(r"\bMOZ_EME\s*=\s*1\b", re.IGNORECASE)),
    )


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _is_binary_file(path: Path) -> bool:
    if path.suffix.lower() in BINARY_EXTENSIONS:
        return True
    try:
        with path.open("rb") as fh:
            sample = fh.read(8192)
    except OSError:
        return True
    return b"\x00" in sample


def check_governance_files(root: Path) -> dict[str, Any]:
    """Check 1: Verify required governance files exist and are non-empty."""
    files_report: dict[str, Any] = {}
    missing: list[str] = []
    empty: list[str] = []

    for rel in GOVERNANCE_FILES:
        path = root / rel
        if not path.is_file():
            missing.append(rel)
            files_report[rel] = {"exists": False, "size_bytes": 0, "sha256": None}
            continue
        size = path.stat().st_size
        if size == 0:
            empty.append(rel)
        files_report[rel] = {
            "exists": True,
            "size_bytes": size,
            "sha256": _sha256_file(path),
        }

    passed = len(missing) == 0 and len(empty) == 0
    return {
        "status": "PASS" if passed else "FAIL",
        "required_count": len(GOVERNANCE_FILES),
        "present_count": len(GOVERNANCE_FILES) - len(missing),
        "missing": missing,
        "empty": empty,
        "files": files_report,
    }


def check_no_app_web(root: Path) -> dict[str, Any]:
    """Check 2: Verify `app/web/` does not exist."""
    web_path = root / "app" / "web"
    exists = web_path.exists() or web_path.is_symlink()
    return {
        "status": "FAIL" if exists else "PASS",
        "path": "app/web",
        "exists": exists,
    }


def check_clean_room_compliance(root: Path) -> dict[str, Any]:
    """Check 3: Verify 0 forbidden clean-room/compliance terms across all text files."""
    self_resolved = Path(__file__).resolve()
    forbidden_terms = _build_forbidden_terms()
    build_flag_patterns = _build_forbidden_build_flag_patterns()

    files_scanned = 0
    files_skipped_binary = 0
    skipped_harnesses: list[str] = []
    violations: list[dict[str, Any]] = []

    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        rel_posix = path.relative_to(root).as_posix()
        if any(part in SKIP_DIR_PARTS for part in path.relative_to(root).parts):
            continue
        if path.resolve() == self_resolved or rel_posix in COMPLIANCE_HARNESS_RELPATHS:
            skipped_harnesses.append(rel_posix)
            continue
        if _is_binary_file(path):
            files_skipped_binary += 1
            continue

        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError as exc:
            violations.append(
                {
                    "file": rel_posix,
                    "category": "read_error",
                    "rule": str(exc),
                    "line": 0,
                }
            )
            continue

        files_scanned += 1
        lowered = text.lower()
        for category, term in forbidden_terms:
            if term in lowered:
                line_no = 0
                for idx, line in enumerate(lowered.splitlines(), start=1):
                    if term in line:
                        line_no = idx
                        break
                violations.append(
                    {
                        "file": rel_posix,
                        "category": category,
                        "rule": f"forbidden_term:{category}",
                        "line": line_no,
                    }
                )

        if rel_posix.startswith("engine/build/"):
            for rule_name, pattern in build_flag_patterns:
                match = pattern.search(text)
                if match is not None:
                    line_no = text.count("\n", 0, match.start()) + 1
                    violations.append(
                        {
                            "file": rel_posix,
                            "category": "build_flag",
                            "rule": rule_name,
                            "line": line_no,
                        }
                    )

    return {
        "status": "PASS" if len(violations) == 0 else "FAIL",
        "files_scanned": files_scanned,
        "files_skipped_binary": files_skipped_binary,
        "files_skipped_self_and_harnesses": sorted(skipped_harnesses),
        "rules_checked": len(forbidden_terms) + len(build_flag_patterns),
        "violations_count": len(violations),
        "violations": violations,
    }


def _check_dart_delimiters(source: str) -> dict[str, Any]:
    """Check balanced `{}` and `()` in a Dart file, ignoring comments and strings.

    Handles:
      - `//` single-line comments
      - `/* ... */` nested block comments (per Dart specification)
      - Raw strings: `r'...'`, `r"..."`, `r'''...'''`, `r\"\"\"...\"\"\"`
      - Triple-quoted strings: `'''...'''`, `\"\"\"...\"\"\"`
      - Single/double-quoted strings with backslash escapes
    """
    stack: list[tuple[str, int]] = []
    errors: list[str] = []
    brace_open = 0
    brace_close = 0
    paren_open = 0
    paren_close = 0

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

        # Nested block comment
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
            continue

        # Raw string literal
        if ch == "r" and i + 1 < n and source[i + 1] in ("'", '"'):
            quote = source[i + 1]
            if source[i + 1 : i + 4] == quote * 3:
                i += 4
                while i < n:
                    if source[i : i + 3] == quote * 3:
                        i += 3
                        break
                    if source[i] == "\n":
                        line += 1
                    i += 1
            else:
                i += 2
                while i < n and source[i] != quote:
                    if source[i] == "\n":
                        line += 1
                    i += 1
                if i < n:
                    i += 1
            continue

        # Triple-quoted string literal
        if ch in ("'", '"') and source[i : i + 3] == ch * 3:
            q3 = ch * 3
            i += 3
            while i < n:
                if source[i] == "\\":
                    if i + 1 < n and source[i + 1] == "\n":
                        line += 1
                    i += 2
                    continue
                if source[i : i + 3] == q3:
                    i += 3
                    break
                if source[i] == "\n":
                    line += 1
                i += 1
            continue

        # Single or double-quoted string literal
        if ch in ("'", '"'):
            quote = ch
            i += 1
            while i < n:
                if source[i] == "\\":
                    if i + 1 < n and source[i + 1] == "\n":
                        line += 1
                    i += 2
                    continue
                if source[i] == quote:
                    i += 1
                    break
                if source[i] == "\n":
                    line += 1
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
            paren_open += 1
            stack.append(("(", line))
        elif ch == ")":
            paren_close += 1
            if not stack or stack[-1][0] != "(":
                errors.append(f"Line {line}: unmatched ')'")
            else:
                stack.pop()

        i += 1

    for delim, open_line in stack:
        errors.append(f"Line {open_line}: unclosed '{delim}'")

    balanced = (
        len(errors) == 0
        and brace_open == brace_close
        and paren_open == paren_close
    )
    return {
        "balanced": balanced,
        "braces": {"open": brace_open, "close": brace_close},
        "parens": {"open": paren_open, "close": paren_close},
        "errors": errors,
    }


def check_dart_balance(root: Path) -> dict[str, Any]:
    """Check 4: Verify balanced `{}` and `()` across all `app/lib/**/*.dart` files."""
    lib_dir = root / "app" / "lib"
    if not lib_dir.is_dir():
        return {
            "status": "FAIL",
            "files_checked": 0,
            "balanced_files": 0,
            "imbalanced_files": [],
            "error": "app/lib directory not found",
        }

    dart_files = sorted(lib_dir.rglob("*.dart"))
    imbalanced: list[dict[str, Any]] = []
    total_braces = 0
    total_parens = 0

    for path in dart_files:
        rel = path.relative_to(root).as_posix()
        try:
            src = path.read_text(encoding="utf-8")
        except OSError as exc:
            imbalanced.append({"file": rel, "errors": [str(exc)]})
            continue

        res = _check_dart_delimiters(src)
        total_braces += res["braces"]["open"]
        total_parens += res["parens"]["open"]
        if not res["balanced"]:
            imbalanced.append({"file": rel, **res})

    passed = len(dart_files) > 0 and len(imbalanced) == 0
    return {
        "status": "PASS" if passed else "FAIL",
        "files_checked": len(dart_files),
        "balanced_files": len(dart_files) - len(imbalanced),
        "total_brace_pairs": total_braces,
        "total_paren_pairs": total_parens,
        "imbalanced_files": imbalanced,
    }


def check_github_workflows(root: Path) -> dict[str, Any]:
    """Check 5: Verify `.github/workflows/*.yml` are non-empty with top-level `name:` and `jobs:`."""
    wf_dir = root / ".github" / "workflows"
    if not wf_dir.is_dir():
        return {
            "status": "FAIL",
            "workflows_checked": 0,
            "valid_workflows": 0,
            "invalid_workflows": [],
            "error": ".github/workflows directory not found",
        }

    wf_files = sorted(wf_dir.glob("*.yml"))
    workflows_report: list[dict[str, Any]] = []
    invalid: list[str] = []

    name_re = re.compile(r"^name\s*:\s*(.+?)\s*$", re.MULTILINE)
    jobs_re = re.compile(r"^jobs\s*:\s*(?:#.*)?$", re.MULTILINE)
    job_id_re = re.compile(r"^  ([A-Za-z_][A-Za-z0-9_-]*)\s*:\s*(?:#.*)?$")

    for wf in wf_files:
        rel = wf.relative_to(root).as_posix()
        size = wf.stat().st_size
        try:
            content = wf.read_text(encoding="utf-8")
        except OSError as exc:
            invalid.append(rel)
            workflows_report.append(
                {
                    "file": rel,
                    "status": "FAIL",
                    "size_bytes": size,
                    "error": str(exc),
                }
            )
            continue

        name_match = name_re.search(content)
        jobs_match = jobs_re.search(content)
        has_name = name_match is not None and bool(name_match.group(1).strip("'\" "))
        has_jobs = jobs_match is not None

        job_ids: list[str] = []
        if jobs_match is not None:
            after_jobs = content[jobs_match.end() :].splitlines()
            for line in after_jobs:
                if line and not line[0].isspace() and not line.lstrip().startswith("#"):
                    break
                jm = job_id_re.match(line)
                if jm is not None:
                    job_ids.append(jm.group(1))

        is_valid = size > 0 and has_name and has_jobs and len(job_ids) > 0
        if not is_valid:
            invalid.append(rel)

        workflows_report.append(
            {
                "file": rel,
                "status": "PASS" if is_valid else "FAIL",
                "size_bytes": size,
                "workflow_name": name_match.group(1).strip("'\" ") if name_match else None,
                "has_top_level_name": has_name,
                "has_top_level_jobs": has_jobs,
                "jobs_defined": job_ids,
            }
        )

    passed = len(wf_files) > 0 and len(invalid) == 0
    return {
        "status": "PASS" if passed else "FAIL",
        "workflows_checked": len(wf_files),
        "valid_workflows": len(wf_files) - len(invalid),
        "invalid_workflows": invalid,
        "workflows": workflows_report,
    }


def check_engine_overlay_modules(root: Path) -> dict[str, Any]:
    """Check 6: Verify all 35 C++20 engine overlay `.cc` modules exist under `engine/src_overlay/prism/`."""
    overlay_dir = root / "engine" / "src_overlay" / "prism"
    if not overlay_dir.is_dir():
        return {
            "status": "FAIL",
            "expected_count": len(EXPECTED_CPP20_OVERLAY_MODULES),
            "found_count": 0,
            "missing": list(EXPECTED_CPP20_OVERLAY_MODULES),
            "unexpected": [],
            "empty": [],
            "error": "engine/src_overlay/prism directory not found",
        }

    discovered = sorted(
        p.relative_to(root).as_posix() for p in overlay_dir.rglob("*.cc") if p.is_file()
    )
    expected_set = set(EXPECTED_CPP20_OVERLAY_MODULES)
    discovered_set = set(discovered)

    missing = sorted(expected_set - discovered_set)
    unexpected = sorted(discovered_set - expected_set)
    empty = sorted(
        rel for rel in discovered if (root / rel).stat().st_size == 0
    )

    passed = (
        len(discovered) == len(EXPECTED_CPP20_OVERLAY_MODULES)
        and len(missing) == 0
        and len(unexpected) == 0
        and len(empty) == 0
    )
    return {
        "status": "PASS" if passed else "FAIL",
        "expected_count": len(EXPECTED_CPP20_OVERLAY_MODULES),
        "found_count": len(discovered),
        "missing": missing,
        "unexpected": unexpected,
        "empty": empty,
        "modules": discovered,
    }


def run_audit(root: Path) -> dict[str, Any]:
    """Execute all 6 QA & security compliance checks and assemble the JSON report."""
    version_path = root / "VERSION"
    version_str = (
        version_path.read_text(encoding="utf-8").strip()
        if version_path.is_file()
        else "unknown"
    )

    checks: dict[str, dict[str, Any]] = {
        "governance_files": check_governance_files(root),
        "no_app_web": check_no_app_web(root),
        "clean_room_compliance": check_clean_room_compliance(root),
        "dart_syntax_balance": check_dart_balance(root),
        "github_workflows": check_github_workflows(root),
        "engine_overlay_cpp20_modules": check_engine_overlay_modules(root),
    }

    passed_checks = sum(1 for c in checks.values() if c["status"] == "PASS")
    failed_checks = len(checks) - passed_checks
    overall_status = "PASS" if failed_checks == 0 else "FAIL"

    return {
        "schema_version": "1.0.0",
        "tool": "tools/audit_repo_qa.py",
        "license": "MIT OR Apache-2.0",
        "repository": root.name,
        "version": version_str,
        "timestamp_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "status": overall_status,
        "summary": {
            "total_checks": len(checks),
            "passed_checks": passed_checks,
            "failed_checks": failed_checks,
        },
        "checks": checks,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Audit the Prism Browser repository for QA and clean-room security compliance."
    )
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Repository root directory (defaults to parent of tools/).",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional path to write the JSON audit report.",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Emit compact single-line JSON instead of indented JSON.",
    )
    args = parser.parse_args(argv)

    root = args.root.resolve()
    report = run_audit(root)
    payload = (
        json.dumps(report, separators=(",", ":"))
        if args.compact
        else json.dumps(report, indent=2)
    ) + "\n"

    if args.output is not None:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(payload, encoding="utf-8")

    sys.stdout.write(payload)
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
