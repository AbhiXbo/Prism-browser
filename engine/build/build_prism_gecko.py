#!/usr/bin/env python3
# Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.89 — Native Gecko 159 Builder & Overlay Installer.

Copies the 35-module C++20 `src_overlay/prism/` tree (including its moz.build),
applies the applyable Gecko 159 integration series (overlay DIRS wiring, XRE
startup profile load, Navigator.webdriver guard), selects the matching
`mozconfig.<target>`, and builds the verified Prism Gecko binary.

The historical 830 design-spec patches are preserved in `gecko_patches/design/`
and are intentionally NOT applied: they never matched upstream.
"""

from __future__ import annotations

import argparse
from collections.abc import Mapping
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

PRISM_VERSION = "0.1.0-alpha.89"
ENGINE_DIR = Path(__file__).resolve().parent.parent
BUILD_DIR = ENGINE_DIR / "build"
PATCHES_DIR = ENGINE_DIR / "gecko_patches"
OVERLAY_DIR = ENGINE_DIR / "src_overlay" / "prism"
REQUIRED_DIFF_MARKERS = ("diff --git ", "--- a/", "+++ b/", "@@ ")

# Configure flags removed in Gecko 159 that cause `./mach build` to abort
# during configure if present in a mozconfig.
REMOVED_GECKO_159_MOZCONFIG_FLAGS: tuple[str, ...] = (
    "--disable-telemetry",
    "--enable-telemetry",
    "--disable-necko-wifi",
    "--disable-gconf",
    "--disable-webrtc",
    "--disable-safe-browsing",
    "--disable-normandy",
    "--disable-pocket",
    "--disable-activity-stream",
    "--disable-fxaccounts",
    "--disable-pulseaudio",
)


def list_patch_series() -> list[Path]:
    series_file = PATCHES_DIR / "series"
    if not series_file.is_file():
        raise FileNotFoundError(f"Missing Gecko patch series file: {series_file}")
    patches: list[Path] = []
    for raw in series_file.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        p = PATCHES_DIR / line
        if not p.is_file():
            raise FileNotFoundError(f"Missing patch in series: {p}")
        patches.append(p)
    return patches


def validate_patch_format(patch: Path) -> None:
    body = patch.read_text(encoding="utf-8", errors="ignore")
    missing = [marker for marker in REQUIRED_DIFF_MARKERS if marker not in body]
    if missing:
        raise ValueError(f"Invalid unified diff in {patch.name}: missing {missing}")


def validate_overlay() -> None:
    required = [
        OVERLAY_DIR / "moz.build",
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.h",
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.cc",
    ]
    missing = [str(path) for path in required if not path.is_file()]
    if missing:
        raise FileNotFoundError(f"Prism Gecko overlay is incomplete: {missing}")


def validate_mozconfig(mozconfig_path: Path) -> None:
    """Reject known-removed Gecko 159 configure flags in a mozconfig file."""
    if not mozconfig_path.is_file():
        raise FileNotFoundError(f"Missing mozconfig file: {mozconfig_path}")
    violations: list[str] = []
    for line_no, raw in enumerate(
        mozconfig_path.read_text(encoding="utf-8").splitlines(), start=1
    ):
        stripped = raw.strip()
        if not stripped or stripped.startswith("#"):
            continue
        try:
            tokens = shlex.split(stripped, comments=True)
        except ValueError:
            tokens = stripped.split("#", 1)[0].split()
        for token in tokens:
            for removed_flag in REMOVED_GECKO_159_MOZCONFIG_FLAGS:
                if token == removed_flag or token.startswith(f"{removed_flag}="):
                    violations.append(f"line {line_no}: {token}")
    if violations:
        details = ", ".join(violations)
        raise ValueError(
            f"Unsupported/removed Gecko 159 mozconfig flag(s) in {mozconfig_path}: "
            f"{details}. Remove these flags before building."
        )


def validate_windows_mozillabuild(
    target: str,
    dry_run: bool = False,
    env: Mapping[str, str] | None = None,
) -> Path | None:
    """Ensure MOZILLABUILD is configured for non-dry-run Windows Gecko builds."""
    if dry_run:
        return None
    if target != "windows-x64" and sys.platform != "win32":
        return None
    env_map = os.environ if env is None else env
    raw_value = (env_map.get("MOZILLABUILD") or "").strip()
    if not raw_value:
        raise RuntimeError(
            "MOZILLABUILD is not set for Windows Gecko 159 build. "
            "Install MozillaBuild (e.g. C:\\mozilla-build) and set the "
            "MOZILLABUILD environment variable to its installation directory "
            "before running a non-dry-run Windows build."
        )
    mozillabuild_dir = Path(raw_value)
    if not mozillabuild_dir.is_dir():
        raise FileNotFoundError(
            f"MOZILLABUILD directory does not exist: {mozillabuild_dir}. "
            "Install MozillaBuild (e.g. C:\\mozilla-build) and point "
            "MOZILLABUILD to a valid installation directory."
        )
    return mozillabuild_dir


def preflight_validate(
    target: str,
    dry_run: bool = False,
    env: Mapping[str, str] | None = None,
) -> Path:
    """Run pre-flight checks before modifying gecko_src or invoking ./mach."""
    validate_overlay()
    mozconfig_src = BUILD_DIR / f"mozconfig.{target}"
    if not mozconfig_src.is_file():
        raise FileNotFoundError(
            f"Unsupported target '{target}' (expected {mozconfig_src})"
        )
    validate_mozconfig(mozconfig_src)
    validate_windows_mozillabuild(target, dry_run=dry_run, env=env)
    return mozconfig_src


def install_overlay(gecko_src: Path, dry_run: bool = False) -> Path:
    if not OVERLAY_DIR.is_dir():
        raise FileNotFoundError(f"Missing Prism C++20 overlay directory: {OVERLAY_DIR}")
    dest = gecko_src / "prism"
    if dry_run:
        return dest
    if dest.exists():
        shutil.rmtree(dest)
    shutil.copytree(OVERLAY_DIR, dest)
    return dest


def apply_patches(gecko_src: Path, dry_run: bool = False) -> list[str]:
    applied: list[str] = []
    for patch in list_patch_series():
        validate_patch_format(patch)
        # A dry-run must prove the patch applies, not merely that it contains
        # diff markers. --3way is avoided so failures are always explicit.
        cmd = ["git", "-C", str(gecko_src), "apply", "--whitespace=nowarn"]
        if dry_run:
            cmd.append("--check")
        cmd.append(str(patch))
        subprocess.run(cmd, check=True)
        applied.append(patch.name)
    return applied


def select_mozconfig(gecko_src: Path, target: str, dry_run: bool = False) -> tuple[Path, Path]:
    mozconfig_src = BUILD_DIR / f"mozconfig.{target}"
    if not mozconfig_src.is_file():
        raise FileNotFoundError(f"Unsupported target '{target}' (expected {mozconfig_src})")
    validate_mozconfig(mozconfig_src)
    mozconfig_dest = gecko_src / "mozconfig"
    if dry_run:
        return mozconfig_src, mozconfig_dest
    gecko_src.mkdir(parents=True, exist_ok=True)
    shutil.copy2(mozconfig_src, mozconfig_dest)
    return mozconfig_src, mozconfig_dest


def resolve_built_binary(obj_dir: Path, target: str) -> Path:
    if target == "windows-x64":
        return obj_dir / "dist" / "bin" / "firefox.exe"
    if target == "macos-arm64":
        # The unofficial branding used by the mozconfigs produces Firefox.app;
        # keep Prism.app as a forward-compatible fallback.
        for bundle in ("Firefox.app", "Prism.app"):
            bundle_bin = obj_dir / "dist" / bundle / "Contents" / "MacOS" / "firefox"
            if bundle_bin.is_file():
                return bundle_bin
    return obj_dir / "dist" / "bin" / "firefox"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description="Build Prism-patched Gecko 159")
    parser.add_argument("--gecko-src", type=Path, required=True, help="Path to Gecko mozilla-central checkout")
    parser.add_argument("--target", choices=["linux-x64", "macos-arm64", "windows-x64"], default="linux-x64")
    parser.add_argument("--out-dir", default=None, help="Optional Gecko objdir name (defaults to obj-prism-<target>)")
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate overlay, patches, and mozconfig without building",
    )
    args = parser.parse_args()

    out_dir_name = args.out_dir or f"obj-prism-{args.target}"
    obj_dir = args.gecko_src / out_dir_name

    preflight_validate(args.target, dry_run=args.dry_run)
    patches = list_patch_series()
    dest = install_overlay(args.gecko_src, dry_run=args.dry_run)
    applied = apply_patches(args.gecko_src, dry_run=args.dry_run)
    mozconfig_src, mozconfig_dest = select_mozconfig(args.gecko_src, args.target, dry_run=args.dry_run)

    summary = {
        "version": PRISM_VERSION,
        "engine": "gecko",
        "target": args.target,
        "overlay_dest": str(dest),
        "patches_count": len(patches),
        "applied_patches": applied,
        "mozconfig_source": str(mozconfig_src),
        "mozconfig_dest": str(mozconfig_dest),
        "obj_dir": str(obj_dir),
        "dry_run": args.dry_run,
    }
    if not args.dry_run:
        env = os.environ.copy()
        env["MOZCONFIG"] = str(mozconfig_dest)
        subprocess.run(["./mach", "build"], cwd=args.gecko_src, env=env, check=True)
        binary = resolve_built_binary(obj_dir, args.target)
        if binary.is_file():
            summary["binary"] = str(binary)
            summary["sha256"] = sha256_file(binary)
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
