#!/usr/bin/env python3
# Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
"""Apply the Prism engine patch series to the real pinned upstream revisions.

This is the CI gate that the historical, non-applyable design patches never had.
It performs a blobless, sparse checkout of exactly the files the series touches,
then either checks or really applies every patch in order.

Pinned revisions:
  * Chromium 159.0.8131.1       (https://chromium.googlesource.com/chromium/src.git)
  * Firefox 159                 (https://github.com/mozilla-firefox/firefox.git)

Examples:
  python3 tools/verify_engine_patch_apply.py --engine both --workdir /tmp/prism-gate
  python3 tools/verify_engine_patch_apply.py --engine gecko --workdir /tmp/prism-gate --check-only
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
SERIES = {
    "chromium": {
        "dir": REPO_ROOT / "engine" / "chromium_patches",
        "series": "series.txt",
        "url": "https://chromium.googlesource.com/chromium/src.git",
        "default_ref": "159.0.8131.1",
    },
    "gecko": {
        "dir": REPO_ROOT / "engine" / "gecko_patches",
        "series": "series",
        "url": "https://github.com/mozilla-firefox/firefox.git",
        "default_ref": "FIREFOX_159_0_RELEASE",
    },
}

TARGET_RE = re.compile(r"^\+\+\+ b/(.+)$", re.MULTILINE)
DIFF_TARGET_RE = re.compile(r"^diff --git a/\S+ b/(\S+)$", re.MULTILINE)


def run(cmd: list[str], *, cwd: Path | None = None, stdin: str | None = None) -> str:
    result = subprocess.run(
        cmd,
        cwd=str(cwd) if cwd else None,
        input=stdin,
        text=True,
        capture_output=True,
    )
    if result.returncode != 0:
        raise RuntimeError(
            "command failed: " + " ".join(cmd) + "\n" + result.stdout + result.stderr
        )
    return result.stdout


def series_entries(engine: str) -> list[Path]:
    info = SERIES[engine]
    series_path = info["dir"] / info["series"]
    entries: list[Path] = []
    for raw in series_path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        patch = info["dir"] / line
        if not patch.is_file():
            raise FileNotFoundError(f"missing patch in {series_path}: {patch}")
        entries.append(patch)
    if not entries:
        raise RuntimeError(f"{series_path} contains no patches")
    return entries


def touched_paths(patches: list[Path]) -> list[str]:
    paths: set[str] = set()
    for patch in patches:
        text = patch.read_text(encoding="utf-8")
        for match in TARGET_RE.finditer(text):
            path = match.group(1).strip()
            if path and path != "/dev/null":
                paths.add(path)
        for match in DIFF_TARGET_RE.finditer(text):
            paths.add(match.group(1).strip())
    if not paths:
        raise RuntimeError("could not derive any target paths from the patch series")
    return sorted(paths)


def prepare_checkout(engine: str, workdir: Path, ref: str, reuse: bool) -> Path:
    info = SERIES[engine]
    dest = workdir / engine
    if dest.exists():
        if not reuse:
            shutil.rmtree(dest)
        else:
            run(["git", "-C", str(dest), "reset", "--hard", "HEAD"])
            run(["git", "-C", str(dest), "clean", "-fd"])

    if not dest.exists():
        dest.parent.mkdir(parents=True, exist_ok=True)
        run(
            [
                "git",
                "clone",
                "--depth=1",
                "--filter=blob:none",
                "--no-checkout",
                "--branch",
                ref,
                info["url"],
                str(dest),
            ]
        )

    patches = series_entries(engine)
    paths = touched_paths(patches)
    run(
        ["git", "-C", str(dest), "sparse-checkout", "set", "--no-cone", "--stdin"],
        stdin="\n".join(paths) + "\n",
    )
    run(["git", "-C", str(dest), "reset", "--hard", "HEAD"])

    missing = [p for p in paths if not (dest / p).is_file()]
    if missing:
        raise RuntimeError(
            f"{engine}: expected upstream files are missing after sparse checkout: {missing}"
        )
    return dest


def apply_series(engine: str, workdir: Path, ref: str, check_only: bool, reuse: bool) -> dict:
    dest = prepare_checkout(engine, workdir, ref, reuse)
    patches = series_entries(engine)
    applied: list[str] = []

    for patch in patches:
        cmd = ["git", "-C", str(dest), "apply", "--whitespace=nowarn"]
        if check_only:
            cmd.append("--check")
        cmd.append(str(patch))
        try:
            run(cmd)
        except RuntimeError as exc:
            raise RuntimeError(
                f"{engine}: patch {patch.name} failed against {ref}:\n{exc}"
            ) from exc
        applied.append(patch.name)

    diff_stat = run(["git", "-C", str(dest), "diff", "--stat"])
    if not check_only:
        # Leave the checkout pristine so callers (e.g. build_prism_*.py
        # --dry-run) can run their own independent `git apply --check`.
        run(["git", "-C", str(dest), "reset", "--hard", "HEAD"])
        run(["git", "-C", str(dest), "clean", "-fd"])

    return {
        "engine": engine,
        "ref": ref,
        "checkout": str(dest),
        "patches": applied,
        "patch_count": len(applied),
        "mode": "check-only" if check_only else "apply-and-reset",
        "changed_files": [ln.split("|")[0].strip() for ln in diff_stat.splitlines() if "|" in ln],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", choices=["chromium", "gecko", "both"], default="both")
    parser.add_argument("--workdir", type=Path, required=True)
    parser.add_argument("--chromium-ref", default=SERIES["chromium"]["default_ref"])
    parser.add_argument("--gecko-ref", default=SERIES["gecko"]["default_ref"])
    parser.add_argument(
        "--check-only",
        action="store_true",
        help="Run git apply --check without modifying the upstream worktree.",
    )
    parser.add_argument(
        "--prepare-only",
        action="store_true",
        help="Only materialize the sparse checkouts; do not apply patches.",
    )
    parser.add_argument(
        "--reuse",
        action="store_true",
        help="Reuse an existing <workdir>/<engine> checkout instead of cloning.",
    )
    args = parser.parse_args()

    engines = ["chromium", "gecko"] if args.engine == "both" else [args.engine]
    report = {
        "tool": "verify_engine_patch_apply",
        "license": "MIT OR Apache-2.0",
        "pinned_refs": {
            "chromium": SERIES["chromium"]["default_ref"],
            "gecko": SERIES["gecko"]["default_ref"],
        },
        "results": [],
    }
    try:
        for engine in engines:
            ref = args.chromium_ref if engine == "chromium" else args.gecko_ref
            if args.prepare_only:
                dest = prepare_checkout(engine, args.workdir, ref, args.reuse)
                report["results"].append(
                    {
                        "engine": engine,
                        "ref": ref,
                        "checkout": str(dest),
                        "mode": "prepare-only",
                    }
                )
            else:
                report["results"].append(
                    apply_series(engine, args.workdir, ref, args.check_only, args.reuse)
                )
    except Exception as exc:  # noqa: BLE001 - CLI must report a clean failure
        print(json.dumps({**report, "status": "FAIL", "error": str(exc)}, indent=2))
        return 1

    report["status"] = "PASS"
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
