#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser v0.1.0 — CycloneDX 1.5 SBOM Generator.

Stdlib-only Python 3 tool that scans the locked Prism Browser v0.1.0 repository
(`engine/`, `daemon/`, `app/`, `tools/`, `docs/`), computes per-subsystem file
counts and SHA-256 digests, hashes key native binaries (`daemon/prismd` and
`engine/ffi/libprism_engine.so`), verifies `VERSION` and `LICENSE`
(`MIT OR Apache-2.0`), and emits a CycloneDX 1.5-compatible JSON SBOM to stdout
or to `--out <path>`.

Exit code: 0 on PASS, 1 if any required verification check fails.
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import sys
from typing import Any
import uuid

CYCLONEDX_SCHEMA = "http://cyclonedx.org/schema/bom-1.5.schema.json"
BOM_FORMAT = "CycloneDX"
SPEC_VERSION = "1.5"
EXPECTED_LICENSE = "MIT OR Apache-2.0"
TOOL_NAME = "prism-generate-sbom"

SCANNED_SUBSYSTEMS: tuple[tuple[str, str, str], ...] = (
    ("engine", "library", "Native C++20 anti-detect engine overlay, C-ABI FFI, and Chromium/Gecko patch series"),
    ("daemon", "application", "Native C++20 Control Plane daemon (prismd) with AES-256-GCM vault and audit ledger"),
    ("app", "application", "Flutter multi-platform Profile Manager UI and Android/iOS Companion bridges"),
    ("tools", "library", "Stdlib-only QA, patch verification, real-device capture validation, and SBOM tooling"),
    ("docs", "data", "Architecture, build, security, QA, and release engineering documentation"),
)

if os.name == "nt":
    KEY_BINARIES = (
        ("daemon/prismd.exe", "Native C++20 Control Plane Daemon executable"),
        ("engine/ffi/prism_engine.dll", "Native C-ABI shared library exporting 64 Prism Engine symbols"),
    )
elif sys.platform == "darwin":
    KEY_BINARIES = (
        ("daemon/prismd", "Native C++20 Control Plane Daemon executable"),
        ("engine/ffi/libprism_engine.dylib", "Native C-ABI shared library exporting 64 Prism Engine symbols"),
    )
else:
    KEY_BINARIES = (
        ("daemon/prismd", "Native C++20 Control Plane Daemon executable"),
        ("engine/ffi/libprism_engine.so", "Native C-ABI shared library exporting 64 Prism Engine symbols"),
    )

IGNORED_DIR_NAMES: frozenset[str] = frozenset(
    {
        ".git",
        "__pycache__",
        ".dart_tool",
        ".idea",
        ".vscode",
        ".pytest_cache",
        ".mypy_cache",
    }
)

IGNORED_FILE_SUFFIXES: frozenset[str] = frozenset({".pyc", ".pyo"})

_SEMVER_RE = re.compile(
    r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$"
)


def _sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _resolve_timestamp(explicit_timestamp: str | None) -> str:
    if explicit_timestamp:
        return explicit_timestamp
    source_date_epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if source_date_epoch:
        try:
            dt = datetime.fromtimestamp(int(source_date_epoch), tz=timezone.utc)
            return dt.strftime("%Y-%m-%dT%H:%M:%SZ")
        except ValueError:
            pass
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def verify_version_file(repo_root: Path) -> dict[str, Any]:
    """Verify that repository VERSION exists and contains a valid semver string."""
    version_path = repo_root / "VERSION"
    if not version_path.is_file():
        return {
            "path": "VERSION",
            "exists": False,
            "valid": False,
            "version": "0.0.0-unknown",
            "size_bytes": 0,
            "sha256": None,
            "reason": "VERSION file not found",
        }

    raw = version_path.read_text(encoding="utf-8").strip()
    valid = bool(raw and _SEMVER_RE.match(raw))
    return {
        "path": "VERSION",
        "exists": True,
        "valid": valid,
        "version": raw if raw else "0.0.0-unknown",
        "size_bytes": version_path.stat().st_size,
        "sha256": _sha256_file(version_path),
        "reason": None if valid else f"Invalid semver string in VERSION: {raw!r}",
    }


def verify_license_file(repo_root: Path) -> dict[str, Any]:
    """Verify that repository LICENSE declares dual MIT OR Apache-2.0."""
    license_path = repo_root / "LICENSE"
    if not license_path.is_file():
        return {
            "path": "LICENSE",
            "exists": False,
            "valid": False,
            "expression": "NOASSERTION",
            "size_bytes": 0,
            "sha256": None,
            "reason": "LICENSE file not found",
        }

    content = license_path.read_text(encoding="utf-8")
    has_dual = bool(re.search(r"\bMIT\s+OR\s+Apache-2\.0\b", content, flags=re.IGNORECASE))
    has_mit = bool(re.search(r"\bMIT\b", content))
    has_apache = bool(re.search(r"\bApache-2\.0\b", content, flags=re.IGNORECASE))
    valid = has_dual and has_mit and has_apache
    return {
        "path": "LICENSE",
        "exists": True,
        "valid": valid,
        "expression": EXPECTED_LICENSE if valid else "NOASSERTION",
        "size_bytes": license_path.stat().st_size,
        "sha256": _sha256_file(license_path),
        "reason": None if valid else "LICENSE does not declare dual MIT OR Apache-2.0",
    }


def _iter_subsystem_files(subsystem_dir: Path) -> list[Path]:
    if not subsystem_dir.is_dir():
        return []
    files: list[Path] = []
    for path in sorted(subsystem_dir.rglob("*")):
        if not path.is_file():
            continue
        rel_parts = path.relative_to(subsystem_dir).parts
        if any(part in IGNORED_DIR_NAMES for part in rel_parts):
            continue
        if path.suffix.lower() in IGNORED_FILE_SUFFIXES:
            continue
        files.append(path)
    return files


def scan_subsystem(repo_root: Path, name: str, comp_type: str, description: str) -> dict[str, Any]:
    """Scan a locked repository directory and compute file counts, byte total, and tree SHA-256."""
    sub_dir = repo_root / name
    if not sub_dir.is_dir():
        return {
            "name": name,
            "component_type": comp_type,
            "description": description,
            "path": f"{name}/",
            "exists": False,
            "file_count": 0,
            "total_bytes": 0,
            "tree_sha256": None,
            "extensions": {},
        }

    files = _iter_subsystem_files(sub_dir)
    tree_hasher = hashlib.sha256()
    total_bytes = 0
    ext_counts: dict[str, int] = {}

    for path in files:
        rel_posix = path.relative_to(repo_root).as_posix()
        size = path.stat().st_size
        file_hash = _sha256_file(path)
        total_bytes += size
        ext = path.suffix.lower() if path.suffix else "<no_ext>"
        ext_counts[ext] = ext_counts.get(ext, 0) + 1
        tree_hasher.update(f"{rel_posix}\0{size}\0{file_hash}\n".encode("utf-8"))

    sorted_exts = dict(sorted(ext_counts.items()))
    return {
        "name": name,
        "component_type": comp_type,
        "description": description,
        "path": f"{name}/",
        "exists": True,
        "file_count": len(files),
        "total_bytes": total_bytes,
        "tree_sha256": tree_hasher.hexdigest(),
        "extensions": sorted_exts,
    }


def inspect_binary(repo_root: Path, rel_path: str, description: str) -> dict[str, Any]:
    """Inspect a key native binary and compute its SHA-256 digest and size."""
    bin_path = repo_root / rel_path
    if not bin_path.is_file():
        return {
            "path": rel_path,
            "name": Path(rel_path).name,
            "description": description,
            "exists": False,
            "size_bytes": 0,
            "executable": False,
            "sha256": None,
        }

    return {
        "path": rel_path,
        "name": bin_path.name,
        "description": description,
        "exists": True,
        "size_bytes": bin_path.stat().st_size,
        "executable": os.access(bin_path, os.X_OK),
        "sha256": _sha256_file(bin_path),
    }


def generate_cyclonedx_sbom(
    repo_root: Path,
    timestamp: str | None = None,
) -> tuple[dict[str, Any], bool]:
    """Build a CycloneDX 1.5 JSON SBOM dictionary and return (sbom, passed)."""
    version_info = verify_version_file(repo_root)
    license_info = verify_license_file(repo_root)
    version = version_info["version"]
    license_expr = license_info["expression"]

    subsystems = [
        scan_subsystem(repo_root, name, comp_type, desc)
        for name, comp_type, desc in SCANNED_SUBSYSTEMS
    ]
    binaries = [
        inspect_binary(repo_root, rel_path, desc)
        for rel_path, desc in KEY_BINARIES
    ]

    errors: list[str] = []
    if not version_info["valid"]:
        errors.append(version_info["reason"] or "VERSION verification failed")
    if not license_info["valid"]:
        errors.append(license_info["reason"] or "LICENSE verification failed")
    for sub in subsystems:
        if not sub["exists"]:
            errors.append(f"Required subsystem directory missing: {sub['path']}")
    for binary in binaries:
        if not binary["exists"]:
            errors.append(f"Key binary missing: {binary['path']}")

    passed = len(errors) == 0

    total_files = sum(sub["file_count"] for sub in subsystems)
    total_bytes = sum(sub["total_bytes"] for sub in subsystems)

    # Deterministic serialNumber derived from version + hashes for reproducible builds.
    serial_seed_parts = [
        version,
        version_info["sha256"] or "",
        license_info["sha256"] or "",
        *(sub["tree_sha256"] or "" for sub in subsystems),
        *(binary["sha256"] or "" for binary in binaries),
    ]
    serial_uuid = uuid.uuid5(uuid.NAMESPACE_URL, "prism-browser:" + "|".join(serial_seed_parts))

    root_ref = f"pkg:generic/prism-browser@{version}"
    resolved_ts = _resolve_timestamp(timestamp)

    components: list[dict[str, Any]] = []
    root_depends_on: list[str] = []

    # Subsystem components
    for sub in subsystems:
        bom_ref = f"subsystem:{sub['name']}"
        root_depends_on.append(bom_ref)
        comp: dict[str, Any] = {
            "type": sub["component_type"],
            "bom-ref": bom_ref,
            "name": f"prism-{sub['name']}",
            "version": version,
            "scope": "required",
            "description": sub["description"],
            "licenses": [{"expression": license_expr}],
            "purl": f"pkg:generic/prism-browser-{sub['name']}@{version}",
            "properties": [
                {"name": "prism:path", "value": sub["path"]},
                {"name": "prism:exists", "value": str(sub["exists"]).lower()},
                {"name": "prism:file_count", "value": str(sub["file_count"])},
                {"name": "prism:total_bytes", "value": str(sub["total_bytes"])},
                {
                    "name": "prism:extensions",
                    "value": json.dumps(sub["extensions"], separators=(",", ":"), sort_keys=True),
                },
            ],
        }
        if sub["tree_sha256"]:
            comp["hashes"] = [{"alg": "SHA-256", "content": sub["tree_sha256"]}]
        components.append(comp)

    # Key binary components
    for binary in binaries:
        bom_ref = f"binary:{binary['path']}"
        root_depends_on.append(bom_ref)
        comp = {
            "type": "file",
            "bom-ref": bom_ref,
            "name": binary["name"],
            "version": version,
            "scope": "required",
            "description": binary["description"],
            "licenses": [{"expression": license_expr}],
            "properties": [
                {"name": "prism:path", "value": binary["path"]},
                {"name": "prism:exists", "value": str(binary["exists"]).lower()},
                {"name": "prism:size_bytes", "value": str(binary["size_bytes"])},
                {"name": "prism:executable", "value": str(binary["executable"]).lower()},
            ],
        }
        if binary["sha256"]:
            comp["hashes"] = [{"alg": "SHA-256", "content": binary["sha256"]}]
        components.append(comp)

    # Governance metadata files (VERSION and LICENSE)
    for gov_name, gov_info, gov_desc in (
        ("VERSION", version_info, "Repository semantic version declaration"),
        ("LICENSE", license_info, "Repository dual MIT OR Apache-2.0 license declaration"),
    ):
        bom_ref = f"file:{gov_name}"
        root_depends_on.append(bom_ref)
        comp = {
            "type": "file",
            "bom-ref": bom_ref,
            "name": gov_name,
            "version": version,
            "scope": "required",
            "description": gov_desc,
            "licenses": [{"expression": license_expr}],
            "properties": [
                {"name": "prism:path", "value": gov_info["path"]},
                {"name": "prism:exists", "value": str(gov_info["exists"]).lower()},
                {"name": "prism:valid", "value": str(gov_info["valid"]).lower()},
                {"name": "prism:size_bytes", "value": str(gov_info["size_bytes"])},
            ],
        }
        if gov_info["sha256"]:
            comp["hashes"] = [{"alg": "SHA-256", "content": gov_info["sha256"]}]
        components.append(comp)

    dependencies: list[dict[str, Any]] = [
        {
            "ref": root_ref,
            "dependsOn": root_depends_on,
        },
        {
            "ref": "subsystem:daemon",
            "dependsOn": [
                f"binary:{KEY_BINARIES[0][0]}",
                "subsystem:engine",
            ],
        },
        {
            "ref": "subsystem:engine",
            "dependsOn": [
                f"binary:{KEY_BINARIES[1][0]}",
            ],
        },
    ]

    sbom: dict[str, Any] = {
        "$schema": CYCLONEDX_SCHEMA,
        "bomFormat": BOM_FORMAT,
        "specVersion": SPEC_VERSION,
        "serialNumber": f"urn:uuid:{serial_uuid}",
        "version": 1,
        "metadata": {
            "timestamp": resolved_ts,
            "tools": {
                "components": [
                    {
                        "type": "application",
                        "bom-ref": f"tool:{TOOL_NAME}",
                        "name": TOOL_NAME,
                        "version": version,
                        "licenses": [{"expression": EXPECTED_LICENSE}],
                    }
                ]
            },
            "component": {
                "type": "application",
                "bom-ref": root_ref,
                "name": "prism-browser",
                "version": version,
                "description": "Prism Browser locked 2-layer native C++20 engine/daemon and Flutter UI",
                "licenses": [{"expression": license_expr}],
                "purl": root_ref,
                "properties": [
                    {"name": "prism:version_valid", "value": str(version_info["valid"]).lower()},
                    {"name": "prism:version_sha256", "value": version_info["sha256"] or ""},
                    {"name": "prism:license_valid", "value": str(license_info["valid"]).lower()},
                    {"name": "prism:license_expression", "value": license_expr},
                    {"name": "prism:license_sha256", "value": license_info["sha256"] or ""},
                    {"name": "prism:scanned_directories", "value": ",".join(s["path"] for s in subsystems)},
                    {"name": "prism:total_scanned_files", "value": str(total_files)},
                    {"name": "prism:total_scanned_bytes", "value": str(total_bytes)},
                    {
                        "name": "prism:key_binaries_present",
                        "value": f"{sum(1 for b in binaries if b['exists'])}/{len(binaries)}",
                    },
                ],
            },
            "licenses": [{"expression": license_expr}],
        },
        "components": components,
        "dependencies": dependencies,
        "properties": [
            {"name": "prism:verification_status", "value": "PASS" if passed else "FAIL"},
            {"name": "prism:error_count", "value": str(len(errors))},
            {"name": "prism:errors", "value": json.dumps(errors, separators=(",", ":"))},
        ],
    }
    return sbom, passed


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    default_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description="Generate a CycloneDX 1.5 JSON SBOM for the Prism Browser v0.1.0 repository."
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=default_root,
        help="Path to the Prism Browser repository root (default: parent of tools/).",
    )
    parser.add_argument(
        "--out",
        type=Path,
        default=None,
        help="Optional output path to write the CycloneDX 1.5 JSON SBOM (default: stdout).",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Emit compact single-line JSON instead of 2-space indented JSON.",
    )
    parser.add_argument(
        "--timestamp",
        type=str,
        default=None,
        help="Optional UTC ISO-8601 timestamp override for reproducible SBOM generation.",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root = args.repo_root.resolve()
    sbom, passed = generate_cyclonedx_sbom(repo_root, timestamp=args.timestamp)

    if args.compact:
        payload = json.dumps(sbom, separators=(",", ":")) + "\n"
    else:
        payload = json.dumps(sbom, indent=2) + "\n"

    if args.out is not None:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(payload, encoding="utf-8")
    else:
        sys.stdout.write(payload)

    return 0 if passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
