#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Prism Browser v0.1.0 — Engineering Coverage Matrix Generator.

Stdlib-only Python 3.10+ tool that inspects the locked Prism Browser v0.1.0
repository layout and emits a structured JSON engineering coverage matrix:
  - engine/src_overlay/prism/           (native C++20 modules)
  - engine/chromium_patches/            (Chromium native C++ patch series)
  - engine/gecko_patches/               (Gecko native C++ patch series)
  - engine/ffi/prism_cabi.h             (exported C-ABI `prism_*` functions)
  - daemon/src/                         (native C++20 control-plane daemon)
  - app/lib/                            (Flutter desktop/mobile UI & FFI client)
  - tools/capture/samples/              (real-device hardware capture samples)
  - corpus/anchors/                     (hardware & OS fingerprint anchors)
"""

from __future__ import annotations

import argparse
from collections import Counter
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import sys
from typing import Any

BLOCK_COMMENT_RE = re.compile(r"/\*.*?\*/", re.DOTALL)
LINE_COMMENT_RE = re.compile(r"//[^\n]*")
CABI_EXPORT_RE = re.compile(
    r"PRISM_CABI_EXPORT\s+([A-Za-z0-9_*\s]+?)\s+(prism_[A-Za-z0-9_]+)\s*\(([^)]*)\)\s*;",
    re.MULTILINE | re.DOTALL,
)
WHITESPACE_RE = re.compile(r"\s+")

HEADER_SUFFIXES = {".h", ".hpp", ".hh"}
SOURCE_SUFFIXES = {".cc", ".cpp", ".cxx", ".c"}


def _normalize_ws(text: str) -> str:
    return WHITESPACE_RE.sub(" ", text).strip()


def _count_lines(path: Path) -> int:
    return len(path.read_text(encoding="utf-8").splitlines())


def inspect_cpp20_modules(repo_root: Path) -> list[dict[str, Any]]:
    """Inspect native C++20 module directories under engine/src_overlay/prism/."""
    overlay_dir = repo_root / "engine" / "src_overlay" / "prism"
    if not overlay_dir.is_dir():
        raise FileNotFoundError(f"C++20 overlay directory not found: {overlay_dir}")

    modules: list[dict[str, Any]] = []
    for entry in sorted(overlay_dir.iterdir(), key=lambda p: p.name):
        if not entry.is_dir() or entry.name.startswith(".") or entry.name == "__pycache__":
            continue

        headers = sorted(
            p.name for p in entry.iterdir() if p.is_file() and p.suffix in HEADER_SUFFIXES
        )
        sources = sorted(
            p.name for p in entry.iterdir() if p.is_file() and p.suffix in SOURCE_SUFFIXES
        )
        total_lines = sum(_count_lines(entry / filename) for filename in headers + sources)

        modules.append(
            {
                "name": entry.name,
                "path": f"engine/src_overlay/prism/{entry.name}",
                "headers": headers,
                "sources": sources,
                "file_count": len(headers) + len(sources),
                "line_count": total_lines,
            }
        )
    return modules


def inspect_patch_series(
    repo_root: Path, rel_dir: str, series_filename: str
) -> dict[str, Any]:
    """Parse a quilt/git patch series file and verify each patch exists on disk."""
    patch_dir = repo_root / rel_dir
    series_path = patch_dir / series_filename
    if not series_path.is_file():
        raise FileNotFoundError(f"Patch series file not found: {series_path}")

    entries: list[str] = []
    seen: set[str] = set()
    for raw_line in series_path.read_text(encoding="utf-8").splitlines():
        stripped = raw_line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        token = stripped.split()[0]
        if token not in seen:
            seen.add(token)
            entries.append(token)

    patches: list[dict[str, Any]] = []
    missing_on_disk: list[str] = []
    total_bytes = 0
    for filename in entries:
        patch_file = patch_dir / filename
        exists = patch_file.is_file()
        size_bytes = patch_file.stat().st_size if exists else 0
        if not exists:
            missing_on_disk.append(filename)
        total_bytes += size_bytes
        patches.append(
            {
                "filename": filename,
                "exists": exists,
                "size_bytes": size_bytes,
            }
        )

    on_disk_patches = sorted(
        p.name for p in patch_dir.iterdir() if p.is_file() and p.suffix == ".patch"
    )
    unlisted_on_disk = [name for name in on_disk_patches if name not in seen]

    return {
        "directory": rel_dir,
        "series_file": f"{rel_dir}/{series_filename}",
        "count": len(patches),
        "total_bytes": total_bytes,
        "missing_on_disk": missing_on_disk,
        "unlisted_on_disk": unlisted_on_disk,
        "patches": patches,
    }


def inspect_cabi_exports(repo_root: Path) -> dict[str, Any]:
    """Regex-extract exported `prism_*` C-ABI functions from engine/ffi/prism_cabi.h."""
    header_rel = "engine/ffi/prism_cabi.h"
    header_path = repo_root / header_rel
    if not header_path.is_file():
        raise FileNotFoundError(f"C-ABI header file not found: {header_path}")

    raw_text = header_path.read_text(encoding="utf-8")
    cleaned = BLOCK_COMMENT_RE.sub("", raw_text)
    cleaned = LINE_COMMENT_RE.sub("", cleaned)

    symbols: list[dict[str, str]] = []
    seen: set[str] = set()
    for match in CABI_EXPORT_RE.finditer(cleaned):
        return_type = _normalize_ws(match.group(1))
        name = match.group(2).strip()
        parameters = _normalize_ws(match.group(3))
        if name in seen:
            continue
        seen.add(name)
        symbols.append(
            {
                "name": name,
                "return_type": return_type,
                "parameters": parameters,
            }
        )

    return {
        "header_file": header_rel,
        "count": len(symbols),
        "symbol_names": [s["name"] for s in symbols],
        "symbols": symbols,
    }


def inspect_daemon_sources(repo_root: Path) -> dict[str, Any]:
    """Inspect native C++20 daemon source and header files under daemon/src/."""
    daemon_rel = "daemon/src"
    daemon_dir = repo_root / daemon_rel
    if not daemon_dir.is_dir():
        raise FileNotFoundError(f"Daemon source directory not found: {daemon_dir}")

    headers: list[str] = []
    sources: list[str] = []
    files: list[dict[str, Any]] = []
    components: dict[str, dict[str, Any]] = {}
    total_lines = 0

    for entry in sorted(daemon_dir.rglob("*"), key=lambda p: p.relative_to(daemon_dir).as_posix()):
        if not entry.is_file():
            continue
        if entry.suffix in HEADER_SUFFIXES:
            kind = "header"
            headers.append(entry.relative_to(daemon_dir).as_posix())
        elif entry.suffix in SOURCE_SUFFIXES:
            kind = "source"
            sources.append(entry.relative_to(daemon_dir).as_posix())
        else:
            continue

        rel_name = entry.relative_to(daemon_dir).as_posix()
        line_count = _count_lines(entry)
        total_lines += line_count
        files.append(
            {
                "path": f"{daemon_rel}/{rel_name}",
                "filename": rel_name,
                "kind": kind,
                "line_count": line_count,
            }
        )

        comp_name = entry.stem
        comp = components.setdefault(
            comp_name,
            {"name": comp_name, "headers": [], "sources": [], "line_count": 0},
        )
        if kind == "header":
            comp["headers"].append(rel_name)
        else:
            comp["sources"].append(rel_name)
        comp["line_count"] += line_count

    component_list = [components[k] for k in sorted(components)]

    return {
        "directory": daemon_rel,
        "file_count": len(files),
        "header_count": len(headers),
        "source_count": len(sources),
        "component_count": len(component_list),
        "line_count": total_lines,
        "headers": headers,
        "sources": sources,
        "components": component_list,
        "files": files,
    }


def inspect_app_lib(repo_root: Path) -> dict[str, Any]:
    """Inspect Flutter Dart application sources under app/lib/."""
    app_lib_rel = "app/lib"
    app_lib_dir = repo_root / app_lib_rel
    if not app_lib_dir.is_dir():
        raise FileNotFoundError(f"Flutter app/lib directory not found: {app_lib_dir}")

    files: list[dict[str, Any]] = []
    by_layer: Counter[str] = Counter()
    screens: list[str] = []
    total_lines = 0

    for dart_file in sorted(
        app_lib_dir.rglob("*.dart"), key=lambda p: p.relative_to(app_lib_dir).as_posix()
    ):
        rel = dart_file.relative_to(app_lib_dir)
        rel_posix = rel.as_posix()
        layer = rel.parts[0] if len(rel.parts) > 1 else "root"
        line_count = _count_lines(dart_file)
        total_lines += line_count
        by_layer[layer] += 1
        if layer == "screens":
            screens.append(rel_posix)

        files.append(
            {
                "path": f"{app_lib_rel}/{rel_posix}",
                "relative_path": rel_posix,
                "layer": layer,
                "line_count": line_count,
            }
        )

    return {
        "directory": app_lib_rel,
        "file_count": len(files),
        "screen_count": len(screens),
        "line_count": total_lines,
        "by_layer": dict(sorted(by_layer.items())),
        "screens": screens,
        "files": files,
    }


def inspect_capture_samples(repo_root: Path) -> dict[str, Any]:
    """Inspect real-device capture samples under tools/capture/samples/*.json."""
    samples_rel = "tools/capture/samples"
    samples_dir = repo_root / samples_rel
    if not samples_dir.is_dir():
        raise FileNotFoundError(f"Capture samples directory not found: {samples_dir}")

    samples: list[dict[str, Any]] = []
    os_counter: Counter[str] = Counter()
    arch_counter: Counter[str] = Counter()

    for sample_file in sorted(samples_dir.glob("*.json"), key=lambda p: p.name):
        data = json.loads(sample_file.read_text(encoding="utf-8"))
        capture_id = str(data.get("capture_id", sample_file.stem))
        os_family = str(data.get("os_family", "unknown"))
        architecture = str(data.get("architecture", "unknown"))
        os_counter[os_family] += 1
        arch_counter[architecture] += 1

        samples.append(
            {
                "capture_id": capture_id,
                "filename": sample_file.name,
                "os_family": os_family,
                "os_release": str(data.get("os_release", "")),
                "architecture": architecture,
                "hardware_concurrency": int(data.get("hardware_concurrency", 0)),
                "locale": str(data.get("locale", "")),
                "timezone": str(data.get("timezone", "")),
                "gpu_renderer": str(data.get("gpu_renderer", "")),
            }
        )

    return {
        "directory": samples_rel,
        "count": len(samples),
        "by_os_family": dict(sorted(os_counter.items())),
        "by_architecture": dict(sorted(arch_counter.items())),
        "samples": samples,
    }


def inspect_hardware_anchors(repo_root: Path) -> dict[str, Any]:
    """Inspect hardware anchor JSON profiles under corpus/anchors/*.json."""
    anchors_rel = "corpus/anchors"
    anchors_dir = repo_root / anchors_rel
    if not anchors_dir.is_dir():
        raise FileNotFoundError(f"Hardware anchors directory not found: {anchors_dir}")

    anchors: list[dict[str, Any]] = []
    os_counter: Counter[str] = Counter()
    backend_counter: Counter[str] = Counter()

    for anchor_file in sorted(anchors_dir.glob("*.json"), key=lambda p: p.name):
        data = json.loads(anchor_file.read_text(encoding="utf-8"))
        anchor_id = str(data.get("anchor_id", anchor_file.stem))
        os_family = str(data.get("os_family", "unknown"))
        graphics_backend = str(data.get("graphics_backend", "unknown"))
        os_counter[os_family] += 1
        backend_counter[graphics_backend] += 1

        anchors.append(
            {
                "anchor_id": anchor_id,
                "filename": anchor_file.name,
                "os_family": os_family,
                "os_version": str(data.get("os_version", "")),
                "architecture": str(data.get("architecture", "")),
                "graphics_backend": graphics_backend,
                "native_cpp_enforcement": bool(data.get("native_cpp_enforcement", False)),
                "label": str(data.get("label", "")),
            }
        )

    return {
        "directory": anchors_rel,
        "count": len(anchors),
        "by_os_family": dict(sorted(os_counter.items())),
        "by_graphics_backend": dict(sorted(backend_counter.items())),
        "anchors": anchors,
    }


def generate_coverage_matrix(repo_root: Path) -> dict[str, Any]:
    """Build the complete Prism Browser v0.1.0 engineering coverage matrix."""
    resolved_root = repo_root.resolve()
    version_file = resolved_root / "VERSION"
    version = (
        version_file.read_text(encoding="utf-8").strip()
        if version_file.is_file()
        else "unknown"
    )

    cpp20_modules = inspect_cpp20_modules(resolved_root)
    chromium_patches = inspect_patch_series(
        resolved_root, "engine/chromium_patches", "series.txt"
    )
    gecko_patches = inspect_patch_series(
        resolved_root, "engine/gecko_patches", "series"
    )
    cabi_exports = inspect_cabi_exports(resolved_root)
    daemon_sources = inspect_daemon_sources(resolved_root)
    app_lib = inspect_app_lib(resolved_root)
    capture_samples = inspect_capture_samples(resolved_root)
    hardware_anchors = inspect_hardware_anchors(resolved_root)

    cpp20_module_count = len(cpp20_modules)
    cpp20_total_lines = sum(m["line_count"] for m in cpp20_modules)
    chromium_patch_count = chromium_patches["count"]
    gecko_patch_count = gecko_patches["count"]
    cabi_symbol_count = cabi_exports["count"]
    daemon_source_file_count = daemon_sources["file_count"]
    app_dart_file_count = app_lib["file_count"]
    capture_sample_count = capture_samples["count"]
    hardware_anchor_count = hardware_anchors["count"]
    missing_patch_count = len(chromium_patches["missing_on_disk"]) + len(
        gecko_patches["missing_on_disk"]
    )

    subsystems = {
        "engine_overlay": {
            "path": "engine/src_overlay/prism/",
            "module_count": cpp20_module_count,
            "file_count": sum(m["file_count"] for m in cpp20_modules),
            "line_count": cpp20_total_lines,
        },
        "chromium_patches": {
            "path": "engine/chromium_patches/",
            "patch_count": chromium_patch_count,
            "missing_on_disk": len(chromium_patches["missing_on_disk"]),
            "unlisted_on_disk": len(chromium_patches["unlisted_on_disk"]),
        },
        "gecko_patches": {
            "path": "engine/gecko_patches/",
            "patch_count": gecko_patch_count,
            "missing_on_disk": len(gecko_patches["missing_on_disk"]),
            "unlisted_on_disk": len(gecko_patches["unlisted_on_disk"]),
        },
        "cabi_ffi": {
            "path": "engine/ffi/prism_cabi.h",
            "symbol_count": cabi_symbol_count,
        },
        "daemon": {
            "path": "daemon/src/",
            "component_count": daemon_sources["component_count"],
            "file_count": daemon_source_file_count,
            "line_count": daemon_sources["line_count"],
        },
        "app": {
            "path": "app/lib/",
            "file_count": app_dart_file_count,
            "screen_count": app_lib["screen_count"],
            "line_count": app_lib["line_count"],
            "by_layer": app_lib["by_layer"],
        },
        "capture_samples": {
            "path": "tools/capture/samples/",
            "sample_count": capture_sample_count,
            "by_os_family": capture_samples["by_os_family"],
            "by_architecture": capture_samples["by_architecture"],
        },
        "hardware_anchors": {
            "path": "corpus/anchors/",
            "anchor_count": hardware_anchor_count,
            "by_os_family": hardware_anchors["by_os_family"],
            "by_graphics_backend": hardware_anchors["by_graphics_backend"],
        },
    }

    return {
        "tool": "generate_coverage_matrix",
        "schema_version": "2.0.0",
        "layout_version": "v0.1.0",
        "license": "MIT OR Apache-2.0",
        "version": version,
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "repo_root": str(resolved_root),
        "cpp20_module_count": cpp20_module_count,
        "chromium_patch_count": chromium_patch_count,
        "gecko_patch_count": gecko_patch_count,
        "cabi_symbol_count": cabi_symbol_count,
        "daemon_source_file_count": daemon_source_file_count,
        "app_dart_file_count": app_dart_file_count,
        "capture_sample_count": capture_sample_count,
        "hardware_anchor_count": hardware_anchor_count,
        "summary": {
            "cpp20_module_count": cpp20_module_count,
            "cpp20_total_lines": cpp20_total_lines,
            "chromium_patch_count": chromium_patch_count,
            "gecko_patch_count": gecko_patch_count,
            "total_patch_count": chromium_patch_count + gecko_patch_count,
            "missing_patch_count": missing_patch_count,
            "cabi_symbol_count": cabi_symbol_count,
            "daemon_component_count": daemon_sources["component_count"],
            "daemon_source_file_count": daemon_source_file_count,
            "daemon_total_lines": daemon_sources["line_count"],
            "app_dart_file_count": app_dart_file_count,
            "app_screen_count": app_lib["screen_count"],
            "app_total_lines": app_lib["line_count"],
            "capture_sample_count": capture_sample_count,
            "capture_samples_by_os_family": capture_samples["by_os_family"],
            "hardware_anchor_count": hardware_anchor_count,
            "anchors_by_os_family": hardware_anchors["by_os_family"],
            "anchors_by_graphics_backend": hardware_anchors["by_graphics_backend"],
        },
        "subsystems": subsystems,
        "cpp20_modules": cpp20_modules,
        "chromium_patches": chromium_patches,
        "gecko_patches": gecko_patches,
        "cabi_exports": cabi_exports,
        "daemon_sources": daemon_sources,
        "app_lib": app_lib,
        "capture_samples": capture_samples,
        "hardware_anchors": hardware_anchors,
    }


def main(argv: list[str] | None = None) -> int:
    default_root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description=(
            "Generate a structured JSON engineering coverage matrix for Prism Browser v0.1.0."
        )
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
        help="Optional file path to write the JSON coverage matrix.",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Emit compact single-line JSON instead of pretty-printed JSON.",
    )
    args = parser.parse_args(argv)

    matrix = generate_coverage_matrix(args.repo_root)
    indent = None if args.compact else 2
    payload = json.dumps(matrix, indent=indent, sort_keys=False)

    if args.output is not None:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(payload + "\n", encoding="utf-8")

    print(payload)
    return 0


if __name__ == "__main__":
    sys.exit(main())
