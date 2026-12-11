#!/usr/bin/env python3
# Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.89 — Native Gecko 159 Builder & Overlay Installer.

Copies the 35-module C++20 `src_overlay/prism/` tree (including its moz.build),
applies the applyable Gecko 159 (`FIREFOX_159_0_RELEASE`) integration series
(overlay DIRS wiring, XRE startup profile load, Navigator.webdriver guard),
selects the matching `mozconfig.<target>`, and builds the verified Prism Gecko
binary.

The historical 830 design-spec patches are preserved in `gecko_patches/design/`
and are intentionally NOT applied: they never matched upstream.
"""

from __future__ import annotations

import argparse
from collections.abc import Mapping
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

PRISM_VERSION = "0.1.0-alpha.90"
GECKO_RELEASE_TAG = "FIREFOX_159_0_RELEASE"
EXPECTED_CPP20_MODULES = 35
SUPPORTED_TARGETS: tuple[str, ...] = ("linux-x64", "macos-arm64", "windows-x64")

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
    "--disable-gnomeui",
    "--disable-elf-hack",
    "--disable-webrtc",
    "--disable-safe-browsing",
    "--disable-normandy",
    "--disable-pocket",
    "--disable-activity-stream",
    "--disable-fxaccounts",
    "--disable-pulseaudio",
)

# Clean-room policy prohibits proprietary DRM / EME enablement in mozconfigs.
FORBIDDEN_CLEAN_ROOM_MOZCONFIG_TOKENS: tuple[str, ...] = (
    "--enable-" + "eme",
    "MOZ_" + "EME=1",
    "play" + "ready",
    "proprietary_" + "drm",
)


def list_patch_series() -> list[Path]:
    series_file = PATCHES_DIR / "series"
    if not series_file.is_file():
        raise FileNotFoundError(f"Missing Gecko patch series file: {series_file}")
    patches_root = PATCHES_DIR.resolve()
    patches: list[Path] = []
    for raw in series_file.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        p = (PATCHES_DIR / line).resolve()
        try:
            p.relative_to(patches_root)
        except ValueError as exc:
            raise ValueError(f"Patch path escapes gecko_patches/: {line}") from exc
        if not p.is_file():
            raise FileNotFoundError(f"Missing patch in series: {p}")
        patches.append(p)
    if not patches:
        raise ValueError(f"Patch series file is empty: {series_file}")
    return patches


def validate_patch_format(patch: Path) -> None:
    body = patch.read_text(encoding="utf-8", errors="ignore")
    missing = [marker for marker in REQUIRED_DIFF_MARKERS if marker not in body]
    if missing:
        raise ValueError(f"Invalid unified diff in {patch.name}: missing {missing}")


def validate_overlay() -> None:
    if not OVERLAY_DIR.is_dir():
        raise FileNotFoundError(f"Missing Prism C++20 overlay directory: {OVERLAY_DIR}")

    moz_build = OVERLAY_DIR / "moz.build"
    required = [
        moz_build,
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.h",
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.cc",
    ]
    missing = [str(path) for path in required if not path.is_file()]
    if missing:
        raise FileNotFoundError(f"Prism Gecko overlay is incomplete: {missing}")

    moz_build_text = moz_build.read_text(encoding="utf-8")
    listed_cc = set(re.findall(r'"([^"]+\.cc)"', moz_build_text))
    disk_cc = {
        p.relative_to(OVERLAY_DIR).as_posix()
        for p in OVERLAY_DIR.rglob("*.cc")
        if p.is_file()
    }

    stale_in_moz_build = sorted(listed_cc - disk_cc)
    if stale_in_moz_build:
        raise FileNotFoundError(f"Stale UNIFIED_SOURCES entries in {moz_build}: {stale_in_moz_build}")

    unlisted_on_disk = sorted(disk_cc - listed_cc)
    if unlisted_on_disk:
        raise ValueError(f"Overlay .cc files missing from {moz_build}: {unlisted_on_disk}")

    if len(disk_cc) != EXPECTED_CPP20_MODULES:
        raise ValueError(
            f"Expected {EXPECTED_CPP20_MODULES} C++20 overlay modules in {OVERLAY_DIR}, found {len(disk_cc)}"
        )


def validate_gecko_src(gecko_src: Path) -> None:
    if not gecko_src.is_dir():
        raise FileNotFoundError(f"Gecko source directory not found: {gecko_src}")
    if not (gecko_src / ".git").exists():
        raise ValueError(f"Gecko source directory is not a git checkout: {gecko_src}")


def validate_out_dir_name(out_dir_name: str) -> None:
    if (
        not out_dir_name
        or out_dir_name in {".", ".."}
        or "/" in out_dir_name
        or "\\" in out_dir_name
    ):
        raise ValueError(
            f"Invalid --out-dir name '{out_dir_name}': expected a single directory name"
        )


def validate_mozconfig(mozconfig_path: Path) -> None:
    """Reject removed Gecko 159 flags and forbidden clean-room DRM tokens."""
    if not mozconfig_path.is_file():
        raise FileNotFoundError(f"Missing mozconfig file: {mozconfig_path}")
    removed_violations: list[str] = []
    policy_violations: list[str] = []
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
                    removed_violations.append(f"line {line_no}: {token}")
            token_lower = token.lower()
            for forbidden in FORBIDDEN_CLEAN_ROOM_MOZCONFIG_TOKENS:
                forbidden_lower = forbidden.lower()
                if (
                    token_lower == forbidden_lower
                    or token_lower.startswith(f"{forbidden_lower}=")
                    or forbidden_lower in token_lower
                ):
                    policy_violations.append(f"line {line_no}: {token}")
    if removed_violations:
        details = ", ".join(removed_violations)
        raise ValueError(
            f"Unsupported/removed Gecko 159 mozconfig flag(s) in {mozconfig_path}: "
            f"{details}. Remove these flags before building."
        )
    if policy_violations:
        details = ", ".join(policy_violations)
        raise ValueError(
            f"Forbidden clean-room DRM/codec flag(s) in {mozconfig_path}: "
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
    """Run pre-flight checks before modifying gecko_src or invoking mach."""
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
    if dest.is_symlink() or dest.is_file():
        dest.unlink()
    elif dest.is_dir():
        shutil.rmtree(dest)
    shutil.copytree(OVERLAY_DIR, dest)
    return dest


def apply_patches(
    gecko_src: Path,
    dry_run: bool = False,
    patches: list[Path] | None = None,
) -> list[str]:
    if shutil.which("git") is None:
        raise RuntimeError("Required tool 'git' was not found on PATH")
    series = list_patch_series() if patches is None else patches
    applied: list[str] = []
    for patch in series:
        validate_patch_format(patch)
        # A dry-run must prove the patch applies, not merely that it contains
        # diff markers. --3way is avoided so failures are always explicit.
        cmd = ["git", "-C", str(gecko_src), "apply", "--whitespace=nowarn"]
        if dry_run:
            cmd.append("--check")
        cmd.append(str(patch))
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            detail = (res.stderr or res.stdout).strip()
            mode = "dry-run check" if dry_run else "apply"
            raise RuntimeError(
                f"git apply ({mode}) failed for {patch.name}: {detail or f'exit code {res.returncode}'}"
            )
        applied.append(patch.name)
    return applied


def select_mozconfig(
    gecko_src: Path,
    target: str,
    dry_run: bool = False,
    out_dir_name: str | None = None,
) -> tuple[Path, Path]:
    mozconfig_src = BUILD_DIR / f"mozconfig.{target}"
    if not mozconfig_src.is_file():
        raise FileNotFoundError(f"Unsupported target '{target}' (expected {mozconfig_src})")
    validate_mozconfig(mozconfig_src)
    mozconfig_dest = gecko_src / "mozconfig"
    if dry_run:
        return mozconfig_src, mozconfig_dest
    gecko_src.mkdir(parents=True, exist_ok=True)
    if out_dir_name and out_dir_name != f"obj-prism-{target}":
        validate_out_dir_name(out_dir_name)
        text = mozconfig_src.read_text(encoding="utf-8")
        updated = re.sub(
            r"^mk_add_options\s+MOZ_OBJDIR=.*$",
            f"mk_add_options MOZ_OBJDIR=@TOPSRCDIR@/{out_dir_name}",
            text,
            flags=re.MULTILINE,
        )
        mozconfig_dest.write_text(updated, encoding="utf-8")
    else:
        shutil.copy2(mozconfig_src, mozconfig_dest)
    return mozconfig_src, mozconfig_dest


def build_mach_env(
    mozconfig_dest: Path,
    mozillabuild_dir: Path | None = None,
    base_env: Mapping[str, str] | None = None,
) -> dict[str, str]:
    env = dict(os.environ if base_env is None else base_env)
    env["MOZCONFIG"] = str(mozconfig_dest)
    if mozillabuild_dir is not None:
        env["MOZILLABUILD"] = str(mozillabuild_dir)
        msys_bin = mozillabuild_dir / "msys2" / "usr" / "bin"
        if msys_bin.is_dir():
            existing_path = env.get("PATH", "")
            sep = os.pathsep
            path_entries = existing_path.split(sep) if existing_path else []
            if str(msys_bin) not in path_entries:
                env["PATH"] = f"{msys_bin}{sep}{existing_path}" if existing_path else str(msys_bin)
    return env


def run_mach_build(
    gecko_src: Path,
    mozconfig_dest: Path,
    mozillabuild_dir: Path | None = None,
) -> None:
    mach_script = gecko_src / "mach"
    if not mach_script.is_file():
        raise FileNotFoundError(f"Missing Gecko mach entry point: {mach_script}")
    env = build_mach_env(mozconfig_dest, mozillabuild_dir=mozillabuild_dir)
    subprocess.run([sys.executable, str(mach_script), "build"], cwd=gecko_src, env=env, check=True)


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
    parser.add_argument(
        "--gecko-src",
        type=Path,
        default=None,
        help="Path to Gecko mozilla-central checkout (optional with --dry-run for local preflight)",
    )
    parser.add_argument("--target", choices=list(SUPPORTED_TARGETS), default="linux-x64")
    parser.add_argument("--out-dir", default=None, help="Optional Gecko objdir name (defaults to obj-prism-<target>)")
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate overlay, patches, and mozconfig without building",
    )
    args = parser.parse_args()

    if not args.dry_run and args.gecko_src is None:
        parser.error("--gecko-src is required unless --dry-run is set")

    out_dir_name = args.out_dir or f"obj-prism-{args.target}"

    try:
        validate_out_dir_name(out_dir_name)
        mozconfig_src = preflight_validate(args.target, dry_run=args.dry_run)
        patches = list_patch_series()

        if args.dry_run and args.gecko_src is None:
            for patch in patches:
                validate_patch_format(patch)
            for t in SUPPORTED_TARGETS:
                validate_mozconfig(BUILD_DIR / f"mozconfig.{t}")
            summary = {
                "version": PRISM_VERSION,
                "engine": "gecko",
                "gecko_ref": GECKO_RELEASE_TAG,
                "target": args.target,
                "overlay_modules": EXPECTED_CPP20_MODULES,
                "patches_count": len(patches),
                "validated_patches": [p.name for p in patches],
                "mozconfig_source": str(mozconfig_src),
                "patch_apply_checked": False,
                "dry_run": True,
            }
            print(json.dumps(summary, indent=2))
            return 0

        assert args.gecko_src is not None
        validate_gecko_src(args.gecko_src)
        obj_dir = args.gecko_src / out_dir_name
        dest = install_overlay(args.gecko_src, dry_run=args.dry_run)
        applied = apply_patches(args.gecko_src, dry_run=args.dry_run, patches=patches)
        mozconfig_src, mozconfig_dest = select_mozconfig(
            args.gecko_src,
            args.target,
            dry_run=args.dry_run,
            out_dir_name=out_dir_name,
        )

        summary = {
            "version": PRISM_VERSION,
            "engine": "gecko",
            "gecko_ref": GECKO_RELEASE_TAG,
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
            mozillabuild_dir = validate_windows_mozillabuild(args.target, dry_run=False)
            run_mach_build(args.gecko_src, mozconfig_dest, mozillabuild_dir=mozillabuild_dir)
            binary = resolve_built_binary(obj_dir, args.target)
            if binary.is_file():
                summary["binary"] = str(binary)
                summary["sha256"] = sha256_file(binary)
    except subprocess.CalledProcessError as exc:
        print(f"error: command failed ({exc.returncode}): {exc.cmd}", file=sys.stderr)
        return exc.returncode or 1
    except (FileNotFoundError, ValueError, RuntimeError, OSError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
