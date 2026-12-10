#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser v0.0.1-alpha-b08 — Native C++ Patch Series Verifier.

Stdlib-only Python 3.10+ validator that inspects:
  - engine/chromium_patches/series.txt
  - engine/gecko_patches/series

For each series, this tool:
  1. Parses all active patch entries (ignoring blank lines and `#` comments).
  2. Rejects duplicate entries, path traversal, or non-`.patch` filenames.
  3. Verifies every listed `.patch` file exists on disk and is readable UTF-8.
  4. Validates unified-diff structure (`diff --git`, `--- a/`, `+++ b/`, `@@`).
  5. Verifies zero orphan `.patch` files exist on disk outside the series file.
  6. Prints a structured JSON report and exits 0 on pass, 1 on failure.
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

DIFF_GIT_RE = re.compile(r"^diff --git a/(\S+) b/(\S+)$")
MINUS_A_RE = re.compile(r"^--- a/(\S+)")
PLUS_B_RE = re.compile(r"^\+\+\+ b/(\S+)")
HUNK_RE = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")

SERIES_TARGETS: tuple[tuple[str, str, str], ...] = (
    ("chromium", "engine/chromium_patches", "series.txt"),
    ("gecko", "engine/gecko_patches", "series"),
)


def _sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def parse_series_file(series_path: Path) -> tuple[list[str], list[str]]:
    """Return (entries, errors) from a quilt/git patch series file."""
    errors: list[str] = []
    entries: list[str] = []
    seen: set[str] = set()

    if not series_path.is_file():
        return entries, [f"Series file not found: {series_path}"]

    try:
        raw_lines = series_path.read_text(encoding="utf-8").splitlines()
    except OSError as exc:
        return entries, [f"Failed to read series file {series_path}: {exc}"]

    for line_no, raw_line in enumerate(raw_lines, start=1):
        stripped = raw_line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        # Strip optional inline quilt comment or options if ever present
        token = stripped.split()[0]
        if "/" in token or "\\" in token or token in (".", ".."):
            errors.append(
                f"Line {line_no}: invalid patch path '{token}' (must be a bare filename)"
            )
            continue
        if not token.endswith(".patch"):
            errors.append(
                f"Line {line_no}: entry '{token}' does not end with '.patch'"
            )
            continue
        if token in seen:
            errors.append(f"Line {line_no}: duplicate series entry '{token}'")
            continue
        seen.add(token)
        entries.append(token)

    if not entries:
        errors.append(f"Series file contains no patch entries: {series_path}")

    return entries, errors


def validate_patch_file(patch_path: Path) -> dict[str, Any]:
    """Validate unified-diff headers and structure for a single `.patch` file."""
    result: dict[str, Any] = {
        "file": patch_path.name,
        "exists": patch_path.is_file(),
        "valid": False,
        "bytes": 0,
        "sha256": None,
        "diff_blocks": 0,
        "hunk_count": 0,
        "target_files": [],
        "headers": {
            "diff_git": False,
            "minus_a": False,
            "plus_b": False,
            "hunk_at_at": False,
        },
        "errors": [],
    }

    if not patch_path.is_file():
        result["errors"].append(f"Missing patch file on disk: {patch_path.name}")
        return result

    try:
        raw_bytes = patch_path.read_bytes()
    except OSError as exc:
        result["errors"].append(f"Failed to read patch file: {exc}")
        return result

    result["bytes"] = len(raw_bytes)
    result["sha256"] = _sha256_bytes(raw_bytes)

    if not raw_bytes:
        result["errors"].append("Patch file is empty")
        return result

    try:
        text = raw_bytes.decode("utf-8")
    except UnicodeDecodeError as exc:
        result["errors"].append(f"Patch file is not valid UTF-8: {exc}")
        return result

    lines = text.splitlines()

    # Split into per-file diff blocks starting at each `diff --git` header.
    blocks: list[list[str]] = []
    current_block: list[str] | None = None
    for line in lines:
        if line.startswith("diff --git "):
            if current_block is not None:
                blocks.append(current_block)
            current_block = [line]
        elif current_block is not None:
            current_block.append(line)
    if current_block is not None:
        blocks.append(current_block)

    if not blocks:
        result["errors"].append("Missing required 'diff --git a/... b/...' header")
        return result

    has_diff_git = True
    all_minus_a = True
    all_plus_b = True
    all_hunks = True
    total_hunks = 0
    target_files: list[str] = []

    for idx, block in enumerate(blocks, start=1):
        header_match = DIFF_GIT_RE.match(block[0])
        if not header_match:
            has_diff_git = False
            result["errors"].append(
                f"Block {idx}: malformed 'diff --git' header: {block[0]!r}"
            )
        else:
            target_files.append(header_match.group(2))

        block_minus_a = any(MINUS_A_RE.match(ln) for ln in block[1:])
        block_plus_b = any(PLUS_B_RE.match(ln) for ln in block[1:])
        block_hunks = sum(1 for ln in block[1:] if HUNK_RE.match(ln))

        if not block_minus_a:
            all_minus_a = False
            result["errors"].append(
                f"Block {idx}: missing required '--- a/...' unified-diff header"
            )
        if not block_plus_b:
            all_plus_b = False
            result["errors"].append(
                f"Block {idx}: missing required '+++ b/...' unified-diff header"
            )
        if block_hunks == 0:
            all_hunks = False
            result["errors"].append(
                f"Block {idx}: missing required '@@ -l,s +l,s @@' hunk header"
            )
        total_hunks += block_hunks

    result["diff_blocks"] = len(blocks)
    result["hunk_count"] = total_hunks
    result["target_files"] = target_files
    result["headers"] = {
        "diff_git": has_diff_git,
        "minus_a": all_minus_a,
        "plus_b": all_plus_b,
        "hunk_at_at": all_hunks,
    }
    result["valid"] = len(result["errors"]) == 0
    return result


def verify_series(
    repo_root: Path,
    engine_name: str,
    rel_dir: str,
    series_filename: str,
) -> dict[str, Any]:
    """Validate one patch series directory and its series index file."""
    patch_dir = repo_root / rel_dir
    series_path = patch_dir / series_filename

    entries, series_errors = parse_series_file(series_path)

    disk_patches = (
        sorted(p.name for p in patch_dir.glob("*.patch") if p.is_file())
        if patch_dir.is_dir()
        else []
    )
    entry_set = set(entries)
    orphan_patches = [name for name in disk_patches if name not in entry_set]

    patch_results: list[dict[str, Any]] = []
    missing_patches: list[str] = []
    invalid_patches: list[str] = []

    for entry in entries:
        patch_report = validate_patch_file(patch_dir / entry)
        patch_results.append(patch_report)
        if not patch_report["exists"]:
            missing_patches.append(entry)
        elif not patch_report["valid"]:
            invalid_patches.append(entry)

    all_errors = list(series_errors)
    if orphan_patches:
        all_errors.append(
            f"Orphan .patch files outside {series_filename}: {', '.join(orphan_patches)}"
        )

    passed = (
        len(all_errors) == 0
        and len(missing_patches) == 0
        and len(invalid_patches) == 0
        and len(orphan_patches) == 0
    )

    return {
        "engine": engine_name,
        "directory": rel_dir,
        "series_file": f"{rel_dir}/{series_filename}",
        "status": "PASS" if passed else "FAIL",
        "series_count": len(entries),
        "disk_patch_count": len(disk_patches),
        "valid_patch_count": sum(1 for p in patch_results if p["valid"]),
        "missing_patches": missing_patches,
        "invalid_patches": invalid_patches,
        "orphan_patches": orphan_patches,
        "series_errors": all_errors,
        "patches": patch_results,
    }


def run_verification(repo_root: Path) -> dict[str, Any]:
    """Verify all configured patch series under repo_root."""
    series_reports: dict[str, dict[str, Any]] = {}
    for engine_name, rel_dir, series_filename in SERIES_TARGETS:
        series_reports[engine_name] = verify_series(
            repo_root=repo_root,
            engine_name=engine_name,
            rel_dir=rel_dir,
            series_filename=series_filename,
        )

    total_series_entries = sum(r["series_count"] for r in series_reports.values())
    total_valid_patches = sum(r["valid_patch_count"] for r in series_reports.values())
    total_missing = sum(len(r["missing_patches"]) for r in series_reports.values())
    total_invalid = sum(len(r["invalid_patches"]) for r in series_reports.values())
    total_orphans = sum(len(r["orphan_patches"]) for r in series_reports.values())
    all_passed = all(r["status"] == "PASS" for r in series_reports.values())

    return {
        "tool": "verify_patch_series",
        "schema_version": "1.0.0",
        "license": "MIT OR Apache-2.0",
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "repo_root": str(repo_root.resolve()),
        "status": "PASS" if all_passed else "FAIL",
        "summary": {
            "total_series_entries": total_series_entries,
            "total_valid_patches": total_valid_patches,
            "total_missing_patches": total_missing,
            "total_invalid_patches": total_invalid,
            "total_orphan_patches": total_orphans,
        },
        "series": series_reports,
    }


def main(argv: list[str] | None = None) -> int:
    default_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description="Validate Prism Browser Chromium and Gecko native C++ patch series."
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=default_root,
        help="Path to the Prism Browser repository root (default: parent of scripts/).",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional path to write the JSON verification report.",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Emit compact single-line JSON instead of pretty-printed JSON.",
    )
    args = parser.parse_args(argv)

    report = run_verification(args.repo_root.resolve())
    indent = None if args.compact else 2
    payload = json.dumps(report, indent=indent, sort_keys=False)

    if args.output is not None:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(payload + "\n", encoding="utf-8")

    print(payload)
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
