#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser — Unified Repository Verification Gate Runner.

Stdlib-only Python 3 script that executes all six repository verification gates
sequentially from the repository root, emits a structured JSON summary:

    {"status": "PASS" | "FAIL", "gates": [...]}

and exits 0 if and only if all six gates exit with code 0.

Verification gates (in execution order):
  1. tools/verify_patch_series.py
  2. tools/capture/validate_capture_corpus.py
  3. tools/audit_repo_qa.py
  4. tools/generate_coverage_matrix.py
  5. tools/generate_sbom.py
  6. python3 -m unittest discover -s tools/tests -p "test_*.py"
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
import json
from pathlib import Path
import subprocess
import sys
import time
from typing import Any


@dataclass(frozen=True)
class GateSpec:
    """Definition of a single repository verification gate."""

    index: int
    name: str
    args: tuple[str, ...]
    script_relpath: str | None = None


GATES: tuple[GateSpec, ...] = (
    GateSpec(
        index=1,
        name="verify_patch_series",
        args=("tools/verify_patch_series.py",),
        script_relpath="tools/verify_patch_series.py",
    ),
    GateSpec(
        index=2,
        name="validate_capture_corpus",
        args=("tools/capture/validate_capture_corpus.py",),
        script_relpath="tools/capture/validate_capture_corpus.py",
    ),
    GateSpec(
        index=3,
        name="audit_repo_qa",
        args=("tools/audit_repo_qa.py",),
        script_relpath="tools/audit_repo_qa.py",
    ),
    GateSpec(
        index=4,
        name="generate_coverage_matrix",
        args=("tools/generate_coverage_matrix.py",),
        script_relpath="tools/generate_coverage_matrix.py",
    ),
    GateSpec(
        index=5,
        name="generate_sbom",
        args=("tools/generate_sbom.py",),
        script_relpath="tools/generate_sbom.py",
    ),
    GateSpec(
        index=6,
        name="unittest_suite",
        args=("-m", "unittest", "discover", "-s", "tools/tests", "-p", "test_*.py"),
        script_relpath=None,
    ),
)


def _extract_summary(stdout: str, stderr: str) -> str:
    """Extract a concise single-line summary from gate stdout/stderr."""
    stripped = stdout.strip()
    if stripped.startswith("{") and stripped.endswith("}"):
        try:
            payload = json.loads(stripped)
            if isinstance(payload, dict):
                if "status" in payload:
                    return f"json.status={payload['status']}"
                if "bomFormat" in payload:
                    components = payload.get("components", [])
                    count = len(components) if isinstance(components, list) else 0
                    return (
                        f"bomFormat={payload['bomFormat']} "
                        f"specVersion={payload.get('specVersion', 'unknown')} "
                        f"components={count}"
                    )
                if "summary" in payload and isinstance(payload["summary"], dict):
                    return json.dumps(payload["summary"], separators=(",", ":"))
                return f"json_keys={','.join(list(payload.keys())[:5])}"
        except json.JSONDecodeError:
            pass

    for stream in (stdout, stderr):
        lines = [line.strip() for line in stream.splitlines() if line.strip()]
        if lines:
            return lines[-1][:240]
    return ""


def _tail_lines(text: str, max_lines: int = 8, max_chars: int = 1200) -> str:
    """Return the last few non-empty lines of text, bounded in length."""
    lines = [line.rstrip() for line in text.splitlines() if line.strip()]
    if not lines:
        return ""
    joined = "\n".join(lines[-max_lines:])
    if len(joined) > max_chars:
        return joined[-max_chars:]
    return joined


def run_gate(
    gate: GateSpec,
    repo_root: Path,
    python_exe: str,
    timeout_s: float,
) -> dict[str, Any]:
    """Execute one verification gate and return its structured result record."""
    cmd = [python_exe, *gate.args]
    start = time.monotonic()

    if gate.script_relpath is not None:
        script_path = repo_root / gate.script_relpath
        if not script_path.is_file():
            duration_ms = round((time.monotonic() - start) * 1000.0, 2)
            return {
                "index": gate.index,
                "name": gate.name,
                "command": cmd,
                "status": "FAIL",
                "returncode": 127,
                "duration_ms": duration_ms,
                "stdout_bytes": 0,
                "stderr_bytes": 0,
                "summary": f"missing script: {gate.script_relpath}",
                "error": f"Gate script not found: {script_path}",
            }

    try:
        proc = subprocess.run(
            cmd,
            cwd=str(repo_root),
            capture_output=True,
            text=True,
            timeout=timeout_s,
            check=False,
        )
    except subprocess.TimeoutExpired as exc:
        duration_ms = round((time.monotonic() - start) * 1000.0, 2)
        return {
            "index": gate.index,
            "name": gate.name,
            "command": cmd,
            "status": "FAIL",
            "returncode": -1,
            "duration_ms": duration_ms,
            "stdout_bytes": len(exc.stdout or b""),
            "stderr_bytes": len(exc.stderr or b""),
            "summary": f"timeout after {timeout_s}s",
            "error": f"Gate timed out after {timeout_s} seconds",
        }
    except OSError as exc:
        duration_ms = round((time.monotonic() - start) * 1000.0, 2)
        return {
            "index": gate.index,
            "name": gate.name,
            "command": cmd,
            "status": "FAIL",
            "returncode": -1,
            "duration_ms": duration_ms,
            "stdout_bytes": 0,
            "stderr_bytes": 0,
            "summary": f"os error: {exc}",
            "error": str(exc),
        }

    duration_ms = round((time.monotonic() - start) * 1000.0, 2)
    passed = proc.returncode == 0
    record: dict[str, Any] = {
        "index": gate.index,
        "name": gate.name,
        "command": cmd,
        "status": "PASS" if passed else "FAIL",
        "returncode": proc.returncode,
        "duration_ms": duration_ms,
        "stdout_bytes": len(proc.stdout.encode("utf-8")),
        "stderr_bytes": len(proc.stderr.encode("utf-8")),
        "summary": _extract_summary(proc.stdout, proc.stderr),
    }
    if not passed:
        stderr_tail = _tail_lines(proc.stderr)
        stdout_tail = _tail_lines(proc.stdout)
        if stderr_tail:
            record["stderr_tail"] = stderr_tail
        if stdout_tail:
            record["stdout_tail"] = stdout_tail
    return record


def run_all_gates(
    repo_root: Path,
    python_exe: str = sys.executable,
    timeout_s: float = 300.0,
    fail_fast: bool = False,
) -> dict[str, Any]:
    """Run all configured verification gates sequentially and build the report."""
    suite_start = time.monotonic()
    results: list[dict[str, Any]] = []

    for gate in GATES:
        result = run_gate(gate, repo_root, python_exe, timeout_s)
        results.append(result)
        if fail_fast and result["status"] != "PASS":
            break

    total_duration_ms = round((time.monotonic() - suite_start) * 1000.0, 2)
    passed_count = sum(1 for item in results if item["returncode"] == 0)
    failed_count = len(results) - passed_count
    all_passed = len(results) == len(GATES) and passed_count == len(GATES)

    return {
        "status": "PASS" if all_passed else "FAIL",
        "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "repo_root": str(repo_root),
        "total_gates": len(GATES),
        "executed_gates": len(results),
        "passed_gates": passed_count,
        "failed_gates": failed_count,
        "total_duration_ms": total_duration_ms,
        "gates": results,
    }


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    """Parse CLI arguments."""
    default_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description="Run all six Prism Browser repository verification gates sequentially."
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=default_root,
        help="Path to the Prism Browser repository root (default: parent of tools/).",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional path to write the structured JSON summary.",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Emit compact single-line JSON instead of indented JSON.",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=300.0,
        help="Per-gate timeout in seconds (default: 300.0).",
    )
    parser.add_argument(
        "--fail-fast",
        action="store_true",
        help="Stop executing remaining gates after the first failure.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    """CLI entry point."""
    args = parse_args(argv)
    repo_root = args.repo_root.resolve()
    report = run_all_gates(
        repo_root=repo_root,
        python_exe=sys.executable,
        timeout_s=args.timeout,
        fail_fast=args.fail_fast,
    )
    rendered = (
        json.dumps(report, separators=(",", ":"))
        if args.compact
        else json.dumps(report, indent=2)
    )
    if args.output is not None:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(rendered + "\n", encoding="utf-8")
    print(rendered)
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
