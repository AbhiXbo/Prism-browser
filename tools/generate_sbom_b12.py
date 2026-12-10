#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser v0.0.1-alpha-b12 — SPDX-2.3 SBOM Generator.

Stdlib-only Python 3.10+ tool that scans the Prism Browser repository,
verifies dual MIT OR Apache-2.0 licensing in ``LICENSE``, verifies zero
third-party runtime packages in ``flutter_studio/pubspec.yaml``, counts files
across all ten Prism Browser subsystems, and emits an SPDX-2.3-style JSON
Software Bill of Materials (SBOM).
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

SPDX_VERSION = "SPDX-2.3"
SPDX_DATA_LICENSE = "CC0-1.0"
EXPECTED_LICENSE = "MIT OR Apache-2.0"
COPYRIGHT_TEXT = "Copyright (c) 2026 Prism Browser Contributors."
TOOL_CREATOR = "Tool: prism-generate-sbom-b12"

SUBSYSTEMS: tuple[str, ...] = (
    "engine",
    "flutter_studio",
    "prism_app",
    "corpus",
    "mobile",
    "sync_server_v1",
    "sync_daemon",
    "proxy_daemon",
    "tests",
    "docs",
)

IGNORED_DIR_NAMES: frozenset[str] = frozenset(
    {
        "__pycache__",
        ".git",
        ".dart_tool",
        ".idea",
        ".vscode",
        ".pytest_cache",
        ".mypy_cache",
    }
)

IGNORED_FILE_SUFFIXES: frozenset[str] = frozenset({".pyc", ".pyo"})

ALLOWED_FLUTTER_SDK_PROVIDERS: frozenset[str] = frozenset({"flutter", "dart"})

_SPDX_ID_SANITIZE_RE = re.compile(r"[^A-Za-z0-9.-]+")
_YAML_KEY_RE = re.compile(r"^([A-Za-z0-9_.-]+)\s*:\s*(.*)$")


def _sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _sha1_file(path: Path) -> str:
    digest = hashlib.sha1()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _spdx_id(prefix: str, raw_name: str) -> str:
    sanitized = _SPDX_ID_SANITIZE_RE.sub("-", raw_name).strip("-")
    return f"SPDXRef-{prefix}-{sanitized}"


def _read_version(repo_root: Path) -> str:
    version_path = repo_root / "VERSION"
    if not version_path.is_file():
        return "0.0.1-alpha-b12"
    text = version_path.read_text(encoding="utf-8").strip()
    return text or "0.0.1-alpha-b12"


def verify_license(repo_root: Path) -> dict[str, Any]:
    """Verify that repository LICENSE declares dual MIT OR Apache-2.0."""
    license_path = repo_root / "LICENSE"
    if not license_path.is_file():
        return {
            "path": "LICENSE",
            "exists": False,
            "valid": False,
            "license": "NOASSERTION",
            "sha256": None,
            "reason": "LICENSE file not found",
        }

    content = license_path.read_text(encoding="utf-8")
    has_dual_expression = bool(
        re.search(r"\bMIT\s+OR\s+Apache-2\.0\b", content, flags=re.IGNORECASE)
    )
    has_mit = bool(re.search(r"\bMIT\b", content))
    has_apache = bool(re.search(r"\bApache-2\.0\b", content, flags=re.IGNORECASE))
    valid = has_dual_expression and has_mit and has_apache

    return {
        "path": "LICENSE",
        "exists": True,
        "valid": valid,
        "license": EXPECTED_LICENSE if valid else "NOASSERTION",
        "sha256": _sha256_file(license_path),
        "reason": None if valid else "LICENSE does not declare dual MIT OR Apache-2.0",
    }


def _strip_yaml_comment(line: str) -> str:
    in_single = False
    in_double = False
    for idx, ch in enumerate(line):
        if ch == "'" and not in_double:
            in_single = not in_single
        elif ch == '"' and not in_single:
            in_double = not in_double
        elif ch == "#" and not in_single and not in_double:
            return line[:idx]
    return line


def _parse_pubspec_dependency_sections(yaml_text: str) -> dict[str, dict[str, dict[str, str] | str]]:
    """Minimal stdlib-only parser for pubspec.yaml dependencies/dev_dependencies."""
    sections: dict[str, dict[str, dict[str, str] | str]] = {
        "dependencies": {},
        "dev_dependencies": {},
    }
    current_section: str | None = None
    current_pkg: str | None = None
    pkg_indent: int | None = None

    for raw_line in yaml_text.splitlines():
        cleaned = _strip_yaml_comment(raw_line).rstrip()
        if not cleaned.strip():
            continue

        indent = len(cleaned) - len(cleaned.lstrip(" "))
        stripped = cleaned.strip()

        if indent == 0:
            match = _YAML_KEY_RE.match(stripped)
            if match and match.group(1) in sections:
                current_section = match.group(1)
            else:
                current_section = None
            current_pkg = None
            pkg_indent = None
            continue

        if current_section is None:
            continue

        match = _YAML_KEY_RE.match(stripped)
        if not match:
            continue

        key, value = match.group(1), match.group(2).strip()
        if pkg_indent is None or indent <= pkg_indent:
            pkg_indent = indent
            current_pkg = key
            if value:
                sections[current_section][key] = value.strip("'\"")
            else:
                sections[current_section][key] = {}
        elif current_pkg is not None:
            entry = sections[current_section].get(current_pkg)
            if isinstance(entry, dict):
                entry[key] = value.strip("'\"")

    return sections


def verify_pubspec(repo_root: Path) -> dict[str, Any]:
    """Verify zero third-party packages in flutter_studio/pubspec.yaml."""
    rel_path = "flutter_studio/pubspec.yaml"
    pubspec_path = repo_root / rel_path
    if not pubspec_path.is_file():
        return {
            "path": rel_path,
            "exists": False,
            "valid": False,
            "sdk_runtime_deps": [],
            "sdk_dev_deps": [],
            "third_party_runtime_deps": -1,
            "third_party_runtime_packages": [],
            "third_party_dev_deps": -1,
            "third_party_dev_packages": [],
            "sha256": None,
            "reason": f"{rel_path} not found",
        }

    yaml_text = pubspec_path.read_text(encoding="utf-8")
    sections = _parse_pubspec_dependency_sections(yaml_text)

    def _classify(deps: dict[str, dict[str, str] | str]) -> tuple[list[str], list[str]]:
        sdk_pkgs: list[str] = []
        third_party_pkgs: list[str] = []
        for pkg_name, spec in sorted(deps.items()):
            if (
                isinstance(spec, dict)
                and set(spec.keys()) == {"sdk"}
                and spec.get("sdk") in ALLOWED_FLUTTER_SDK_PROVIDERS
            ):
                sdk_pkgs.append(pkg_name)
            else:
                third_party_pkgs.append(pkg_name)
        return sdk_pkgs, third_party_pkgs

    sdk_runtime, tp_runtime = _classify(sections["dependencies"])
    sdk_dev, tp_dev = _classify(sections["dev_dependencies"])
    valid = len(tp_runtime) == 0 and len(tp_dev) == 0

    reason: str | None = None
    if tp_runtime:
        reason = f"Third-party runtime dependencies found: {', '.join(tp_runtime)}"
    elif tp_dev:
        reason = f"Third-party dev dependencies found: {', '.join(tp_dev)}"

    return {
        "path": rel_path,
        "exists": True,
        "valid": valid,
        "sdk_runtime_deps": sdk_runtime,
        "sdk_dev_deps": sdk_dev,
        "third_party_runtime_deps": len(tp_runtime),
        "third_party_runtime_packages": tp_runtime,
        "third_party_dev_deps": len(tp_dev),
        "third_party_dev_packages": tp_dev,
        "sha256": _sha256_file(pubspec_path),
        "reason": reason,
    }


def _iter_subsystem_files(repo_root: Path, subsystem_dir: Path) -> list[Path]:
    if not subsystem_dir.is_dir():
        return []
    files: list[Path] = []
    for path in sorted(subsystem_dir.rglob("*")):
        if not path.is_file():
            continue
        rel_parts = path.relative_to(repo_root).parts
        if any(part in IGNORED_DIR_NAMES or part.startswith(".") for part in rel_parts):
            continue
        if path.suffix in IGNORED_FILE_SUFFIXES:
            continue
        files.append(path)
    return files


def _package_verification_code(file_paths: list[Path]) -> str:
    """Compute SPDX 2.3 SHA-1 PackageVerificationCode over sorted file hashes."""
    file_sha1s = sorted(_sha1_file(p) for p in file_paths)
    combined = hashlib.sha1("".join(file_sha1s).encode("ascii")).hexdigest()
    return combined


def scan_subsystems(repo_root: Path) -> dict[str, dict[str, Any]]:
    """Count files and compute verification hashes for each Prism Browser subsystem."""
    results: dict[str, dict[str, Any]] = {}
    for name in SUBSYSTEMS:
        subsystem_dir = repo_root / name
        files = _iter_subsystem_files(repo_root, subsystem_dir)
        total_bytes = sum(p.stat().st_size for p in files)
        results[name] = {
            "path": name,
            "exists": subsystem_dir.is_dir(),
            "file_count": len(files),
            "total_bytes": total_bytes,
            "spdx_id": _spdx_id("Package", name),
            "verification_code": _package_verification_code(files),
        }
    return results


def generate_sbom(repo_root: Path) -> dict[str, Any]:
    """Generate an SPDX-2.3-style JSON SBOM for the Prism Browser repository."""
    repo_root = repo_root.resolve()
    version = _read_version(repo_root)
    license_info = verify_license(repo_root)
    pubspec_info = verify_pubspec(repo_root)
    subsystems_info = scan_subsystems(repo_root)

    concluded_license = license_info["license"]
    created_ts = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    all_subsystem_files: list[Path] = []
    for name in SUBSYSTEMS:
        all_subsystem_files.extend(_iter_subsystem_files(repo_root, repo_root / name))
    root_verification_code = _package_verification_code(all_subsystem_files)
    total_subsystem_files = sum(info["file_count"] for info in subsystems_info.values())
    total_subsystem_bytes = sum(info["total_bytes"] for info in subsystems_info.values())

    root_spdx_id = "SPDXRef-Package-prism-browser"
    doc_namespace = (
        f"https://prism-browser.org/spdx/prism-browser-{version}-{root_verification_code[:12]}"
    )

    packages: list[dict[str, Any]] = [
        {
            "SPDXID": root_spdx_id,
            "name": "prism-browser",
            "versionInfo": version,
            "downloadLocation": "NOASSERTION",
            "filesAnalyzed": True,
            "packageVerificationCode": {
                "packageVerificationCodeValue": root_verification_code,
            },
            "licenseConcluded": concluded_license,
            "licenseDeclared": concluded_license,
            "copyrightText": COPYRIGHT_TEXT,
            "primaryPackagePurpose": "APPLICATION",
            "summary": "Prism Browser clean-room multi-profile browser workspace",
            "comment": (
                f"Subsystems: {len(SUBSYSTEMS)}; "
                f"total_subsystem_files={total_subsystem_files}; "
                f"third_party_runtime_deps={pubspec_info['third_party_runtime_deps']}"
            ),
        }
    ]

    relationships: list[dict[str, str]] = [
        {
            "spdxElementId": "SPDXRef-DOCUMENT",
            "relationshipType": "DESCRIBES",
            "relatedSpdxElement": root_spdx_id,
        }
    ]

    for name in SUBSYSTEMS:
        info = subsystems_info[name]
        pkg_id = info["spdx_id"]
        packages.append(
            {
                "SPDXID": pkg_id,
                "name": f"prism-browser-{name}",
                "versionInfo": version,
                "downloadLocation": "NOASSERTION",
                "filesAnalyzed": True,
                "packageVerificationCode": {
                    "packageVerificationCodeValue": info["verification_code"],
                },
                "licenseConcluded": concluded_license,
                "licenseDeclared": concluded_license,
                "copyrightText": COPYRIGHT_TEXT,
                "primaryPackagePurpose": "SOURCE",
                "summary": f"Prism Browser subsystem '{name}' ({info['file_count']} files)",
                "comment": f"path={name}; file_count={info['file_count']}; total_bytes={info['total_bytes']}",
            }
        )
        relationships.append(
            {
                "spdxElementId": root_spdx_id,
                "relationshipType": "CONTAINS",
                "relatedSpdxElement": pkg_id,
            }
        )

    return {
        "spdxVersion": SPDX_VERSION,
        "dataLicense": SPDX_DATA_LICENSE,
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": f"prism-browser-{version}-sbom",
        "documentNamespace": doc_namespace,
        "creationInfo": {
            "created": created_ts,
            "creators": [TOOL_CREATOR],
            "licenseListVersion": "3.24",
        },
        "documentDescribes": [root_spdx_id],
        "license": concluded_license,
        "third_party_runtime_deps": pubspec_info["third_party_runtime_deps"],
        "third_party_dev_deps": pubspec_info["third_party_dev_deps"],
        "total_subsystem_files": total_subsystem_files,
        "total_subsystem_bytes": total_subsystem_bytes,
        "license_verification": license_info,
        "pubspec_verification": pubspec_info,
        "subsystems": subsystems_info,
        "packages": packages,
        "relationships": relationships,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Generate an SPDX-2.3-style JSON SBOM for Prism Browser."
    )
    parser.add_argument(
        "--repo-root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="Path to the Prism Browser repository root.",
    )
    parser.add_argument(
        "--output",
        "-o",
        type=Path,
        default=None,
        help="Optional output file path for the generated SPDX JSON SBOM.",
    )
    parser.add_argument(
        "--quiet",
        action="store_true",
        help="Suppress printing the JSON SBOM to stdout.",
    )
    args = parser.parse_args(argv)

    sbom = generate_sbom(args.repo_root)
    serialized = json.dumps(sbom, indent=2, sort_keys=False) + "\n"

    if args.output is not None:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(serialized, encoding="utf-8")

    if not args.quiet:
        sys.stdout.write(serialized)

    errors: list[str] = []
    if not sbom["license_verification"]["valid"]:
        errors.append(sbom["license_verification"].get("reason") or "Invalid LICENSE")
    if not sbom["pubspec_verification"]["valid"]:
        errors.append(
            sbom["pubspec_verification"].get("reason")
            or "Invalid flutter_studio/pubspec.yaml dependencies"
        )
    if sbom["third_party_runtime_deps"] != 0:
        errors.append(
            f"Expected 0 third-party runtime deps, found {sbom['third_party_runtime_deps']}"
        )

    if errors:
        for err in errors:
            sys.stderr.write(f"SBOM verification failed: {err}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
