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
_GN_SOURCE_RE = re.compile(r'"([^"]+\.(?:h|cc))"')
_GN_MODULE_RE = re.compile(r'prism_module\(\s*"([^"]+)"\s*\)')
_REQUIRED_DIFF_MARKERS: Tuple[str, ...] = ("diff --git ", "--- ", "+++ ", "@@ ")


@dataclass
class ValidationReport:
    valid: bool
    checked_modules: List[str] = field(default_factory=list)
    missing_files: List[str] = field(default_factory=list)
    errors: List[str] = field(default_factory=list)
    file_hashes: Dict[str, str] = field(default_factory=dict)


@dataclass
class SeriesValidationReport:
    valid: bool
    series_path: str
    patches: List[str] = field(default_factory=list)
    errors: List[str] = field(default_factory=list)
    file_hashes: Dict[str, str] = field(default_factory=dict)


def _sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _validate_relative_entry(entry: str) -> Optional[str]:
    """Return an error string if a relative path entry is unsafe, else None."""
    if not entry or "\x00" in entry:
        return f"Invalid empty or NUL-containing path entry: {entry!r}"
    if "\\" in entry:
        return f"Backslash not allowed in relative path entry: {entry!r}"
    p = Path(entry)
    if p.is_absolute() or p.drive:
        return f"Absolute path not allowed: {entry!r}"
    if any(part in ("", ".", "..") for part in entry.split("/")):
        return f"Unsafe path traversal or empty segment in: {entry!r}"
    return None


def _ensure_within(base_resolved: Path, target: Path, label: str) -> Path:
    """Resolve target and verify it stays strictly within base_resolved."""
    resolved = target.resolve()
    if resolved == base_resolved or not resolved.is_relative_to(base_resolved):
        raise ValueError(f"Path escape detected for {label}: {target} resolves outside {base_resolved}")
    return resolved


def detect_chromium_milestone(chromium_src: Path) -> Optional[int]:
    vf = Path(chromium_src) / "chrome" / "VERSION"
    if not vf.is_file():
        return None
    try:
        text = vf.read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError) as exc:
        raise RuntimeError(f"Failed to read Chromium VERSION file {vf}: {exc}") from exc
    m = _MAJOR_RE.search(text)
    return int(m.group(1)) if m else None


def validate_overlay(overlay_root: Path) -> ValidationReport:
    overlay_root = Path(overlay_root)
    rep = ValidationReport(valid=True)
    if not overlay_root.is_dir():
        rep.valid = False
        rep.errors.append(f"Overlay root directory does not exist: {overlay_root}")
        return rep

    overlay_resolved = overlay_root.resolve()
    prism_dir = overlay_root / "prism"
    if not prism_dir.is_dir():
        rep.valid = False
        rep.errors.append(f"Missing prism/ directory under overlay root: {overlay_root}")
        return rep

    try:
        _ensure_within(overlay_resolved, prism_dir, "prism/")
    except ValueError as exc:
        rep.valid = False
        rep.errors.append(str(exc))
        return rep

    build_gn = prism_dir / "BUILD.gn"
    gn_sources: set[str] = set()
    if not build_gn.is_file():
        rep.valid = False
        rep.missing_files.append("prism/BUILD.gn")
        rep.errors.append("Missing prism/BUILD.gn")
    else:
        try:
            _ensure_within(overlay_resolved, build_gn, "prism/BUILD.gn")
            gn_text = build_gn.read_text(encoding="utf-8")
            rep.file_hashes["prism/BUILD.gn"] = _sha256(build_gn)
        except (OSError, UnicodeDecodeError, ValueError) as exc:
            rep.valid = False
            rep.errors.append(f"Failed to validate prism/BUILD.gn: {exc}")
            gn_text = ""

        if gn_text:
            gn_modules = set(_GN_MODULE_RE.findall(gn_text))
            gn_sources = set(_GN_SOURCE_RE.findall(gn_text))
            for mod in MODULES:
                if mod not in gn_modules:
                    rep.valid = False
                    rep.errors.append(f"Module {mod} missing prism_module() target in prism/BUILD.gn")
            extra_gn_mods = sorted(gn_modules - set(MODULES))
            if extra_gn_mods:
                rep.valid = False
                rep.errors.append(f"Unexpected prism_module() targets in prism/BUILD.gn: {extra_gn_mods}")

    disk_sources: set[str] = set()
    extra_dirs = sorted(
        p.name for p in prism_dir.iterdir()
        if p.is_dir() and p.name not in MODULES
    )
    if extra_dirs:
        rep.valid = False
        rep.errors.append(f"Unexpected module directories in prism/: {extra_dirs}")

    for mod in MODULES:
        d = prism_dir / mod
        hdrs = sorted(d.glob("*.h")) if d.is_dir() else []
        ccs = sorted(d.glob("*.cc")) if d.is_dir() else []
        if not hdrs or not ccs:
            rep.valid = False
            rep.missing_files.append(f"prism/{mod}/*.[h|cc]")
            rep.errors.append(f"Missing .h or .cc in {mod}")
            continue
        mod_ok = True
        for f in hdrs + ccs:
            rel_overlay = f.relative_to(overlay_root).as_posix()
            rel_prism = f.relative_to(prism_dir).as_posix()
            try:
                _ensure_within(overlay_resolved, f, rel_overlay)
                rep.file_hashes[rel_overlay] = _sha256(f)
                disk_sources.add(rel_prism)
            except (OSError, ValueError) as exc:
                rep.valid = False
                mod_ok = False
                rep.errors.append(f"Failed to validate {rel_overlay}: {exc}")
        if mod_ok:
            rep.checked_modules.append(mod)

    if gn_sources:
        stale_in_gn = sorted(gn_sources - disk_sources)
        if stale_in_gn:
            rep.valid = False
            rep.missing_files.extend(f"prism/{s}" for s in stale_in_gn)
            rep.errors.append(f"Stale source entries in prism/BUILD.gn not found on disk: {stale_in_gn}")
        unlisted_on_disk = sorted(disk_sources - gn_sources)
        if unlisted_on_disk:
            rep.valid = False
            rep.errors.append(f"Overlay files on disk missing from prism/BUILD.gn: {unlisted_on_disk}")

    return rep


def validate_series(series_file: Path) -> SeriesValidationReport:
    series_file = Path(series_file)
    rep = SeriesValidationReport(valid=True, series_path=str(series_file))
    if not series_file.is_file():
        rep.valid = False
        rep.errors.append(f"Patch series file not found: {series_file}")
        return rep

    patches_root = series_file.parent.resolve()
    try:
        series_text = series_file.read_text(encoding="utf-8")
        rep.file_hashes[series_file.name] = _sha256(series_file)
    except (OSError, UnicodeDecodeError) as exc:
        rep.valid = False
        rep.errors.append(f"Failed to read patch series file {series_file}: {exc}")
        return rep

    seen: set[str] = set()
    for lineno, raw_line in enumerate(series_text.splitlines(), start=1):
        entry = raw_line.strip()
        if not entry or entry.startswith("#"):
            continue
        err = _validate_relative_entry(entry)
        if err:
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: {err}")
            continue
        if entry in seen:
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: Duplicate patch entry {entry!r}")
            continue
        seen.add(entry)

        patch_path = series_file.parent / entry
        try:
            resolved_patch = _ensure_within(patches_root, patch_path, entry)
        except ValueError as exc:
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: {exc}")
            continue

        if not resolved_patch.is_file():
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: Listed patch file does not exist: {entry}")
            continue

        try:
            body = resolved_patch.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as exc:
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: Failed to read patch {entry}: {exc}")
            continue

        if not body.strip():
            rep.valid = False
            rep.errors.append(f"{series_file.name}:{lineno}: Patch file is empty: {entry}")
            continue

        missing_markers = [m for m in _REQUIRED_DIFF_MARKERS if m not in body]
        if missing_markers:
            rep.valid = False
            rep.errors.append(
                f"{series_file.name}:{lineno}: Invalid unified diff in {entry}; missing markers {missing_markers}"
            )
            continue

        rep.patches.append(entry)
        rep.file_hashes[entry] = _sha256(resolved_patch)

    if not rep.patches and not rep.errors:
        rep.valid = False
        rep.errors.append(f"Patch series file {series_file.name} lists zero patches")

    # Detect drift: top-level *.patch files in patches_root not listed in series.txt
    on_disk_top = sorted(
        p.name for p in patches_root.iterdir()
        if p.is_file() and p.suffix == ".patch"
    )
    unlisted = sorted(set(on_disk_top) - seen)
    if unlisted:
        rep.valid = False
        rep.errors.append(f"Unlisted top-level patch files not in {series_file.name}: {unlisted}")

    return rep


def _atomic_write_text(dest: Path, content: str) -> None:
    tmp_path: Optional[Path] = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=dest.parent,
            prefix=f".{dest.name}.",
            suffix=".tmp",
            delete=False,
        ) as tf:
            tmp_path = Path(tf.name)
            tf.write(content)
            tf.flush()
            os.fsync(tf.fileno())
        os.replace(tmp_path, dest)
    except Exception:
        if tmp_path is not None and tmp_path.exists():
            try:
                tmp_path.unlink()
            except OSError:
                pass
        raise


def apply_overlay(
    overlay_root: Path,
    chromium_src: Path,
    *,
    dry_run: bool = False,
    series_file: Optional[Path] = None,
) -> Path:
    overlay_root = Path(overlay_root)
    chromium_src = Path(chromium_src)
    if not overlay_root.is_dir():
        raise FileNotFoundError(f"Overlay root directory not found: {overlay_root}")
    if not chromium_src.is_dir():
        raise FileNotFoundError(f"Chromium source directory not found: {chromium_src}")

    overlay_resolved = overlay_root.resolve()
    chromium_resolved = chromium_src.resolve()
    if chromium_resolved == overlay_resolved or chromium_resolved.is_relative_to(overlay_resolved):
        raise ValueError(
            f"Refusing to apply overlay into overlapping directory: {chromium_resolved}"
        )

    ms = detect_chromium_milestone(chromium_resolved)
    if ms is not None and not (CHROMIUM_MIN_MILESTONE <= ms <= CHROMIUM_MAX_MILESTONE):
        raise ValueError(
            f"Unsupported Chromium milestone M{ms}; expected M{CHROMIUM_MIN_MILESTONE}-M{CHROMIUM_MAX_MILESTONE}"
        )

    rep = validate_overlay(overlay_resolved)
    if not rep.valid:
        raise RuntimeError(f"Overlay validation failed: {rep.errors}")

    series_rep: Optional[SeriesValidationReport] = None
    if series_file is not None:
        series_rep = validate_series(series_file)
        if not series_rep.valid:
            raise RuntimeError(f"Series validation failed: {series_rep.errors}")

    # Pre-validate every destination path before touching disk.
    planned_copies: List[Tuple[str, Path, Path]] = []
    for rel in sorted(rep.file_hashes):
        err = _validate_relative_entry(rel)
        if err:
            raise ValueError(err)
        src = _ensure_within(overlay_resolved, overlay_resolved / rel, rel)
        dst = chromium_resolved / rel
        _ensure_within(chromium_resolved, dst, f"destination {rel}")
        if dst.is_symlink():
            raise ValueError(f"Refusing to overwrite symlink destination: {dst}")
        planned_copies.append((rel, src, dst))

    mpath = _ensure_within(chromium_resolved, chromium_resolved / MANIFEST_FILENAME, MANIFEST_FILENAME)
    if dry_run:
        return mpath

    applied: Dict[str, str] = {}
    for rel, src, dst in planned_copies:
        dst.parent.mkdir(parents=True, exist_ok=True)
        _ensure_within(chromium_resolved, dst.parent, f"parent of {rel}")
        shutil.copy2(src, dst)
        applied[rel] = _sha256(dst)

    manifest_payload: Dict[str, object] = {
        "prism_version": PRISM_VERSION,
        "chromium_milestone": ms,
        "module_count": len(MODULES),
        "modules": list(MODULES),
        "files": applied,
    }
    if series_rep is not None:
        manifest_payload["series"] = {
            "path": series_rep.series_path,
            "patch_count": len(series_rep.patches),
            "patches": list(series_rep.patches),
            "hashes": series_rep.file_hashes,
        }

    _atomic_write_text(mpath, json.dumps(manifest_payload, indent=2) + "\n")
    return mpath


def main(argv: Optional[List[str]] = None) -> int:
    repo_engine_dir = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description="Prism Browser 35-Module C++20 Overlay Patcher")
    parser.add_argument(
        "--overlay",
        default=str(repo_engine_dir / "src_overlay"),
        help="Path to Prism src_overlay directory.",
    )
    parser.add_argument(
        "--series",
        default=str(repo_engine_dir / "chromium_patches" / "series.txt"),
        help="Path to Chromium patch series.txt to validate.",
    )
    parser.add_argument(
        "--skip-series",
        action="store_true",
        help="Skip patch series validation.",
    )
    parser.add_argument(
        "--chromium-src",
        default=None,
        help="Optional Chromium src/ directory to apply the overlay into.",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate overlay, series, and target paths without writing any files.",
    )
    args = parser.parse_args(argv)

    overlay_path = Path(args.overlay)
    series_path: Optional[Path] = None if args.skip_series else Path(args.series)

    try:
        rep = validate_overlay(overlay_path)
        series_rep = validate_series(series_path) if series_path is not None else None
        all_errors = list(rep.errors)
        if series_rep is not None:
            all_errors.extend(series_rep.errors)
        overall_valid = rep.valid and (series_rep is None or series_rep.valid)

        output: Dict[str, object] = {
            "prism_version": PRISM_VERSION,
            "valid": overall_valid,
            "dry_run": bool(args.dry_run),
            "module_count": len(rep.checked_modules),
            "errors": all_errors,
        }
        if series_rep is not None:
            output["series_valid"] = series_rep.valid
            output["patch_count"] = len(series_rep.patches)

        if args.chromium_src is not None and overall_valid:
            mpath = apply_overlay(
                overlay_path,
                Path(args.chromium_src),
                dry_run=bool(args.dry_run),
                series_file=series_path,
            )
            output["applied"] = not args.dry_run
            output["manifest_path"] = str(mpath)

        print(json.dumps(output, indent=2))
        return 0 if overall_valid else 1
    except (OSError, ValueError, RuntimeError) as exc:
        print(
            json.dumps(
                {
                    "prism_version": PRISM_VERSION,
                    "valid": False,
                    "dry_run": bool(args.dry_run),
                    "errors": [str(exc)],
                },
                indent=2,
            )
        )
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
