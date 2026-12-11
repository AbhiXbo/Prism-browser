#!/usr/bin/env python3
# Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.89 — Native Chromium M159 Builder & Overlay Installer.

Copies the 35-module C++20 `src_overlay/prism/` tree, applies the applyable
Chromium 159 integration series (base switch, browser startup hook, renderer
propagation, Blink webdriver guard, GN wiring), validates and configures GN
args for the target platform, and builds the verified Prism Chromium binary.

The historical 835 design-spec patches are preserved in `chromium_patches/design/`
and are intentionally NOT applied: they never matched upstream.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

PRISM_VERSION = "0.1.0-alpha.90"
CHROMIUM_MILESTONE = "M159"
CHROMIUM_PINNED_REF = "159.0.8131.1"
EXPECTED_CPP20_MODULES = 35
REQUIRED_DIFF_MARKERS = ("diff --git ", "--- a/", "+++ b/", "@@ ")

ENGINE_DIR = Path(__file__).resolve().parent.parent
PATCHES_DIR = ENGINE_DIR / "chromium_patches"
OVERLAY_DIR = ENGINE_DIR / "src_overlay" / "prism"
ARGS_DIR = ENGINE_DIR / "build" / "args"

# GN arguments removed upstream before Chromium M159 that cause `gn gen`
# unused-argument warnings or failures.
REMOVED_CHROMIUM_159_GN_ARGS: frozenset[str] = frozenset(
    {
        "enable_nacl",
        "use_goma",
        "goma_dir",
        "enable_google_now",
        "enable_hotwording",
    }
)

# Clean-room, zero-DRM, zero-telemetry, and Prism overlay invariants enforced
# on the effective GN configuration (common.gni + <target>.gn).
REQUIRED_CLEAN_ROOM_GN_ARGS: dict[str, str] = {
    "is_chrome_branded": "false",
    "proprietary_codecs": "false",
    "ffmpeg_branding": '"Chromium"',
    "enable_library_cdms": "false",
    "google_api_key": '""',
    "google_default_client_id": '""',
    "google_default_client_secret": '""',
    "use_official_google_api_keys": "false",
    "enable_reporting": "false",
    "enable_mdns": "false",
    "safe_browsing_mode": "0",
    "enable_remoting": "false",
    "enable_glic": "false",
    "prism_enable_native_profile_loader": "true",
    "prism_cpp20_module_count": str(EXPECTED_CPP20_MODULES),
}

FORBIDDEN_GN_PATTERNS: tuple[str, ...] = (
    r"enable_proprietary_drm\s*=\s*true",
    r"proprietary_codecs\s*=\s*true",
    r'ffmpeg_branding\s*=\s*"Chrome"',
    r"proprietary_drm",
)

TARGET_PLATFORM_EXPECTATIONS: dict[str, dict[str, str]] = {
    "linux-x64": {"target_os": '"linux"', "target_cpu": '"x64"'},
    "macos-arm64": {"target_os": '"mac"', "target_cpu": '"arm64"'},
    "windows-x64": {
        "target_os": '"win"',
        "target_cpu": '"x64"',
    },
}

_GN_ASSIGNMENT_RE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+)$")


def _strip_gn_comment(line: str) -> str:
    """Remove trailing `# ...` comments outside quoted strings."""
    in_quotes = False
    escaped = False
    for idx, ch in enumerate(line):
        if escaped:
            escaped = False
            continue
        if ch == "\\" and in_quotes:
            escaped = True
            continue
        if ch == '"':
            in_quotes = not in_quotes
            continue
        if ch == "#" and not in_quotes:
            return line[:idx]
    return line


def parse_gn_args(path: Path) -> dict[str, str]:
    """Parse top-level `key = value` assignments from a GN args file."""
    if not path.is_file():
        raise FileNotFoundError(f"Missing GN args file: {path}")
    parsed: dict[str, str] = {}
    for line_no, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        cleaned = _strip_gn_comment(raw).strip()
        if not cleaned or cleaned.startswith("import("):
            continue
        match = _GN_ASSIGNMENT_RE.match(cleaned)
        if not match:
            raise ValueError(f"Malformed GN arg assignment in {path}:{line_no}: {raw.strip()!r}")
        key, value = match.group(1), match.group(2).strip()
        parsed[key] = value
    return parsed


def validate_gn_args(target: str) -> tuple[Path, Path, dict[str, str]]:
    """Validate common.gni and <target>.gn against M159 & clean-room invariants."""
    if target not in TARGET_PLATFORM_EXPECTATIONS:
        raise ValueError(f"Unsupported target '{target}'")

    common_gni = ARGS_DIR / "common.gni"
    gn_template = ARGS_DIR / f"{target}.gn"
    if not common_gni.is_file():
        raise FileNotFoundError(f"Missing common GN args file: {common_gni}")
    if not gn_template.is_file():
        raise FileNotFoundError(f"Unsupported target '{target}' (expected {gn_template})")

    for cfg in (common_gni, gn_template):
        text = cfg.read_text(encoding="utf-8")
        for pat in FORBIDDEN_GN_PATTERNS:
            if re.search(pat, text, flags=re.IGNORECASE):
                raise ValueError(f"Forbidden proprietary DRM/codec pattern ({pat}) in {cfg}")

    merged = parse_gn_args(common_gni)
    merged.update(parse_gn_args(gn_template))

    removed = sorted(arg for arg in merged if arg in REMOVED_CHROMIUM_159_GN_ARGS)
    if removed:
        raise ValueError(
            f"Removed Chromium {CHROMIUM_MILESTONE} GN arg(s) present for {target}: {removed}"
        )

    violations: list[str] = []
    for key, expected in REQUIRED_CLEAN_ROOM_GN_ARGS.items():
        actual = merged.get(key)
        if actual != expected:
            violations.append(f"{key}={actual!r} (expected {expected!r})")

    for key, expected in TARGET_PLATFORM_EXPECTATIONS[target].items():
        actual = merged.get(key)
        if actual != expected:
            violations.append(f"{key}={actual!r} (expected {expected!r} for {target})")

    if violations:
        raise ValueError(
            f"GN args policy validation failed for {target}: " + "; ".join(violations)
        )

    return common_gni, gn_template, merged


def list_patch_series() -> list[Path]:
    series_file = PATCHES_DIR / "series.txt"
    if not series_file.is_file():
        raise FileNotFoundError(f"Missing Chromium patch series file: {series_file}")
    patches_root = PATCHES_DIR.resolve()
    patches: list[Path] = []
    seen: set[Path] = set()
    for raw in series_file.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        p = (PATCHES_DIR / line).resolve()
        try:
            p.relative_to(patches_root)
        except ValueError as exc:
            raise ValueError(f"Patch path escapes chromium_patches/: {line}") from exc
        if not p.is_file():
            raise FileNotFoundError(f"Missing patch in series.txt: {p}")
        if p in seen:
            raise ValueError(f"Duplicate patch entry in series.txt: {line}")
        seen.add(p)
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

    build_gn = OVERLAY_DIR / "BUILD.gn"
    required = [
        build_gn,
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.h",
        OVERLAY_DIR / "profile_loader" / "prism_profile_loader.cc",
    ]
    missing = [str(path) for path in required if not path.is_file()]
    if missing:
        raise FileNotFoundError(f"Prism overlay is incomplete: {missing}")

    build_gn_text = build_gn.read_text(encoding="utf-8")
    gn_sources = set(re.findall(r'"([^"]+\.(?:cc|h))"', build_gn_text))
    disk_sources = {
        p.relative_to(OVERLAY_DIR).as_posix()
        for p in OVERLAY_DIR.rglob("*")
        if p.is_file() and p.suffix in {".cc", ".h"}
    }

    stale_in_gn = sorted(gn_sources - disk_sources)
    if stale_in_gn:
        raise FileNotFoundError(f"Stale source entries in {build_gn}: {stale_in_gn}")

    unlisted_on_disk = sorted(disk_sources - gn_sources)
    if unlisted_on_disk:
        raise ValueError(f"Overlay files missing from {build_gn}: {unlisted_on_disk}")

    cc_count = sum(1 for src in disk_sources if src.endswith(".cc"))
    if cc_count != EXPECTED_CPP20_MODULES:
        raise ValueError(
            f"Expected {EXPECTED_CPP20_MODULES} C++20 overlay modules in {OVERLAY_DIR}, found {cc_count}"
        )


def validate_chromium_src(chromium_src: Path, dry_run: bool = False) -> None:
    if not chromium_src.is_dir():
        raise FileNotFoundError(f"Chromium source directory not found: {chromium_src}")
    if not (chromium_src / ".git").exists():
        raise ValueError(f"Chromium source directory is not a git checkout: {chromium_src}")
    if not dry_run and not ((chromium_src / ".gn").is_file() or (chromium_src / "BUILD.gn").is_file()):
        raise ValueError(
            f"Chromium source directory appears incomplete (missing .gn / BUILD.gn): {chromium_src}"
        )


def install_overlay(chromium_src: Path, dry_run: bool = False) -> Path:
    if not OVERLAY_DIR.is_dir():
        raise FileNotFoundError(f"Missing Prism C++20 overlay directory: {OVERLAY_DIR}")
    dest = chromium_src / "prism"
    if dry_run:
        return dest
    if dest.is_symlink() or dest.is_file():
        dest.unlink()
    elif dest.is_dir():
        shutil.rmtree(dest)
    shutil.copytree(OVERLAY_DIR, dest)
    return dest


def apply_patches(
    chromium_src: Path,
    dry_run: bool = False,
    patches: list[Path] | None = None,
) -> list[str]:
    git_bin = shutil.which("git")
    if git_bin is None:
        raise RuntimeError("Required tool 'git' was not found on PATH")
    series = list_patch_series() if patches is None else patches
    applied: list[str] = []
    for patch in series:
        validate_patch_format(patch)
        # --3way is deliberately not used: it can write conflict markers and
        # needs an index line. The series is generated against the pinned tag,
        # so a plain apply is the correct, fail-fast behaviour.
        cmd = [git_bin, "-C", str(chromium_src), "apply", "--whitespace=nowarn"]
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


def _validate_out_dir_name(out_dir_name: str) -> None:
    if (
        not out_dir_name
        or out_dir_name != out_dir_name.strip()
        or out_dir_name in {".", ".."}
        or "/" in out_dir_name
        or "\\" in out_dir_name
    ):
        raise ValueError(f"Invalid --out-dir name '{out_dir_name}': expected a single directory name")


def write_gn_args(chromium_src: Path, target: str, out_dir_name: str, dry_run: bool = False) -> Path:
    _validate_out_dir_name(out_dir_name)
    common_gni, gn_template, _ = validate_gn_args(target)

    out_dir = chromium_src / "out" / out_dir_name
    args_gn = out_dir / "args.gn"
    if dry_run:
        return args_gn

    out_dir.mkdir(parents=True, exist_ok=True)
    common = common_gni.read_text(encoding="utf-8")
    # Strip import("//prism/build/args/common.gni") because common.gni is inlined
    # directly into out/<out_dir>/args.gn (avoids GN missing-import failure).
    platform_lines = [
        ln
        for ln in gn_template.read_text(encoding="utf-8").splitlines()
        if not ln.strip().startswith('import("//prism/build/args/common.gni")')
    ]
    platform_args = "\n".join(platform_lines)
    merged = f"# Generated by build_prism_chromium.py for {target}\n{common}\n{platform_args}\n"
    args_gn.write_text(merged, encoding="utf-8")
    return args_gn


def resolve_built_binary(chromium_src: Path, out_dir_name: str, target: str) -> Path:
    out_dir = chromium_src / "out" / out_dir_name
    if target == "windows-x64":
        return out_dir / "chrome.exe"
    if target == "macos-arm64":
        for bundle_rel in (
            Path("Chromium.app/Contents/MacOS/Chromium"),
            Path("Prism.app/Contents/MacOS/Prism"),
        ):
            candidate = out_dir / bundle_rel
            if candidate.is_file():
                return candidate
    return out_dir / "chrome"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def run_build(chromium_src: Path, out_dir_name: str) -> None:
    resolved: dict[str, str] = {}
    for tool in ("gn", "autoninja"):
        tool_path = shutil.which(tool)
        if tool_path is None:
            raise RuntimeError(f"Required Chromium build tool '{tool}' was not found on PATH")
        resolved[tool] = tool_path
    subprocess.run([resolved["gn"], "gen", f"out/{out_dir_name}"], cwd=chromium_src, check=True)
    subprocess.run(
        [resolved["autoninja"], "-C", f"out/{out_dir_name}", "chrome"],
        cwd=chromium_src,
        check=True,
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="Build Prism-patched Chromium M159")
    parser.add_argument(
        "--chromium-src",
        type=Path,
        default=None,
        help="Path to Chromium src/ checkout (optional when --dry-run is set)",
    )
    parser.add_argument(
        "--target",
        choices=["linux-x64", "macos-arm64", "windows-x64"],
        default="linux-x64",
    )
    parser.add_argument("--out-dir", default="PrismRelease")
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate overlay, patches, and GN args without building",
    )
    args = parser.parse_args()

    try:
        _validate_out_dir_name(args.out_dir)
        validate_overlay()
        validate_gn_args(args.target)
        patches = list_patch_series()
        for patch in patches:
            validate_patch_format(patch)

        if args.chromium_src is None:
            if not args.dry_run:
                raise ValueError("--chromium-src is required unless --dry-run is specified")
            summary = {
                "version": PRISM_VERSION,
                "chromium_milestone": CHROMIUM_MILESTONE,
                "chromium_ref": CHROMIUM_PINNED_REF,
                "target": args.target,
                "overlay_dest": None,
                "patches_count": len(patches),
                "validated_patches": [p.name for p in patches],
                "applied_patches": [],
                "patch_apply_checked": False,
                "args_gn": None,
                "gn_args_validated": True,
                "dry_run": True,
            }
        else:
            validate_chromium_src(args.chromium_src, dry_run=args.dry_run)
            args_gn = write_gn_args(args.chromium_src, args.target, args.out_dir, dry_run=args.dry_run)
            dest = install_overlay(args.chromium_src, dry_run=args.dry_run)
            applied = apply_patches(args.chromium_src, dry_run=args.dry_run, patches=patches)

            summary = {
                "version": PRISM_VERSION,
                "chromium_milestone": CHROMIUM_MILESTONE,
                "chromium_ref": CHROMIUM_PINNED_REF,
                "target": args.target,
                "overlay_dest": str(dest),
                "patches_count": len(patches),
                "applied_patches": applied,
                "patch_apply_checked": True,
                "args_gn": str(args_gn),
                "gn_args_validated": True,
                "dry_run": args.dry_run,
            }
            if not args.dry_run:
                run_build(args.chromium_src, args.out_dir)
                binary = resolve_built_binary(args.chromium_src, args.out_dir, args.target)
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
