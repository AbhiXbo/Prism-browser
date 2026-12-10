#!/usr/bin/env python3
"""Prism Browser v0.0.1-alpha-b12 — Hardware Anchor Corpus Validator (44 Anchors, 0 Contradictions)."""

from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from prism_app.anchors import detect_fingerprint_contradictions


def validate_corpus(anchors_dir: Path | None = None) -> dict:
    target_dir = anchors_dir or (Path(__file__).resolve().parent / "anchors")
    files = sorted(target_dir.glob("*.json"))
    results = []
    total_issues = 0
    for f in files:
        data = json.loads(f.read_text(encoding="utf-8"))
        issues = detect_fingerprint_contradictions(data, has_proxy=True)
        total_issues += len(issues)
        results.append({"file": f.name, "anchor_id": data.get("anchor_id"), "issues": issues})
    return {"checked": len(files), "total_issues": total_issues, "valid": len(files) >= 44 and total_issues == 0, "results": results}


if __name__ == "__main__":
    rep = validate_corpus()
    print(json.dumps({"checked": rep["checked"], "total_issues": rep["total_issues"], "valid": rep["valid"]}, indent=2))
    raise SystemExit(0 if rep["valid"] else 1)
