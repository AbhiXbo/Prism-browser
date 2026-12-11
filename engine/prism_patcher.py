#!/usr/bin/env python3
# Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.0.1-alpha-b01 — Unified 35-Module C++20 Overlay Patcher (Chromium M144–M159)."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

PRISM_VERSION = "0.0.1-alpha-b01"
CHROMIUM_MIN_MILESTONE = 144
CHROMIUM_MAX_MILESTONE = 159
MANIFEST_FILENAME = ".prism_patch_manifest.json"

MODULES: Tuple[str, ...] = (
    "webrtc", "ua", "webgl", "audio", "canvas",
    "fonts", "tls", "media", "screen", "secondary",
    "timezone", "webgpu", "rects", "storage", "intl",
    "sensors", "webgl2", "timing", "math", "plugins",
    "webrtc_codec", "peripheral", "clipboard", "geolocation",
    "speech", "webgpu_wgsl", "webcodecs", "wasm_simd",
    "keyboard_css", "socks5_media_caps", "cursor_biometrics",
    "autofill_vault", "webauthn_fido2", "hardware_bus",
    "profile_loader",
)

_MAJOR_RE = re.compile(r"^MAJOR=(\d+)\s*$", re.MULTILINE)


@dataclass
class ValidationReport:
    valid: bool
    checked_modules: List[str] = field(default_factory=list)
    missing_files: List[str] = field(default_factory=list)
    errors: List[str] = field(default_factory=list)
    file_hashes: Dict[str, str] = field(default_factory=dict)


def _sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def detect_chromium_milestone(chromium_src: Path) -> Optional[int]:
    vf = Path(chromium_src) / "chrome" / "VERSION"
    if not vf.is_file():
        return None
    m = _MAJOR_RE.search(vf.read_text(encoding="utf-8"))
    return int(m.group(1)) if m else None


def validate_overlay(overlay_root: Path) -> ValidationReport:
    overlay_root = Path(overlay_root)
    rep = ValidationReport(valid=True)
    build_gn = overlay_root / "prism" / "BUILD.gn"
    if not build_gn.is_file():
        rep.valid = False
        rep.missing_files.append("prism/BUILD.gn")
        rep.errors.append("Missing prism/BUILD.gn")
    else:
        gn_text = build_gn.read_text(encoding="utf-8")
        rep.file_hashes["prism/BUILD.gn"] = _sha256(build_gn)
        for mod in MODULES:
            if f'"{mod}"' not in gn_text:
                rep.valid = False
                rep.errors.append(f"Module {mod} missing from prism/BUILD.gn")

    for mod in MODULES:
        d = overlay_root / "prism" / mod
        hdrs = sorted(d.glob("*.h")) if d.is_dir() else []
        ccs = sorted(d.glob("*.cc")) if d.is_dir() else []
        if not hdrs or not ccs:
            rep.valid = False
            rep.missing_files.append(f"prism/{mod}/*.[h|cc]")
            rep.errors.append(f"Missing .h or .cc in {mod}")
            continue
        for f in hdrs + ccs:
            rep.file_hashes[f.relative_to(overlay_root).as_posix()] = _sha256(f)
        rep.checked_modules.append(mod)
    return rep


def apply_overlay(overlay_root: Path, chromium_src: Path) -> Path:
    overlay_root = Path(overlay_root)
    chromium_src = Path(chromium_src)
    ms = detect_chromium_milestone(chromium_src)
    if ms is not None and not (CHROMIUM_MIN_MILESTONE <= ms <= CHROMIUM_MAX_MILESTONE):
        raise ValueError(f"Unsupported Chromium milestone M{ms}; expected M144-M159")
    rep = validate_overlay(overlay_root)
    if not rep.valid:
        raise RuntimeError(f"Overlay validation failed: {rep.errors}")
    applied: Dict[str, str] = {}
    for rel in sorted(rep.file_hashes):
        dst = chromium_src / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(overlay_root / rel, dst)
        applied[rel] = _sha256(dst)
    mpath = chromium_src / MANIFEST_FILENAME
    mpath.write_text(json.dumps({
        "prism_version": PRISM_VERSION,
        "chromium_milestone": ms,
        "module_count": len(MODULES),
        "modules": list(MODULES),
        "files": applied,
    }, indent=2) + "\n", encoding="utf-8")
    return mpath


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Prism Browser 35-Module C++20 Overlay Patcher")
    parser.add_argument("--overlay", default=str(Path(__file__).resolve().parent / "src_overlay"))
    args = parser.parse_args(argv)
    rep = validate_overlay(Path(args.overlay))
    print(json.dumps({"prism_version": PRISM_VERSION, "valid": rep.valid, "module_count": len(rep.checked_modules), "errors": rep.errors}, indent=2))
    return 0 if rep.valid else 1


if __name__ == "__main__":
    raise SystemExit(main())
