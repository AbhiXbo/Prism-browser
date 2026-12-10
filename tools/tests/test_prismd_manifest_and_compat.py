# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Export Manifest & Anchor Compatibility Tests."""

from __future__ import annotations

import http.client
import json
import re
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path
from urllib.parse import quote

ROOT = Path(__file__).resolve().parent.parent.parent
PRISMD = ROOT / "daemon" / "prismd"
_HEX64_RE = re.compile(r"^[0-9a-fA-F]{64}$")


def _free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


def _wait_ready(port: int, timeout: float = 5.0) -> None:
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.05)
    raise RuntimeError(f"prismd did not open port {port} within {timeout}s")


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
) -> tuple[int, dict]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    raw = resp.read().decode("utf-8")
    data = json.loads(raw) if raw else {}
    return resp.status, data


class TestPrismdManifestAndCompat(unittest.TestCase):
    def test_01_export_manifest_endpoint(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port)
                conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                try:
                    # 1. Create a profile
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Manifest-Test-Profile",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_create,
                        201,
                        f"Profile creation failed: {prof}",
                    )
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Create a snapshot for the profile
                    q_pid = quote(pid, safe="")
                    st_snap, snap = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{q_pid}/snapshots",
                        {"label": "manifest-baseline"},
                    )
                    self.assertEqual(
                        st_snap,
                        201,
                        f"Snapshot creation failed: {snap}",
                    )
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(
                        snapshot_id,
                        f"Missing snapshot_id in response: {snap}",
                    )

                    # 3. Fetch export manifest -> 200, schema_version, counts >= 1, 64-hex sha256
                    st_manifest, manifest = _request_json(
                        conn,
                        "GET",
                        "/api/v1/export/manifest",
                    )
                    self.assertEqual(
                        st_manifest,
                        200,
                        f"Unexpected GET /api/v1/export/manifest response: {manifest}",
                    )
                    self.assertIsInstance(manifest, dict)

                    self.assertEqual(
                        manifest.get("schema_version"),
                        "prism-export-v1",
                        f"Unexpected schema_version: {manifest}",
                    )

                    profile_count = manifest.get("profile_count")
                    self.assertIsInstance(
                        profile_count,
                        int,
                        f"profile_count must be int: {manifest}",
                    )
                    self.assertNotIsInstance(
                        profile_count,
                        bool,
                        f"profile_count must not be bool: {manifest}",
                    )
                    self.assertGreaterEqual(
                        profile_count,
                        1,
                        f"Expected profile_count >= 1: {manifest}",
                    )

                    snapshot_count = manifest.get("snapshot_count")
                    self.assertIsInstance(
                        snapshot_count,
                        int,
                        f"snapshot_count must be int: {manifest}",
                    )
                    self.assertNotIsInstance(
                        snapshot_count,
                        bool,
                        f"snapshot_count must not be bool: {manifest}",
                    )
                    self.assertGreaterEqual(
                        snapshot_count,
                        1,
                        f"Expected snapshot_count >= 1: {manifest}",
                    )

                    manifest_sha256 = manifest.get("manifest_sha256")
                    self.assertIsInstance(
                        manifest_sha256,
                        str,
                        f"manifest_sha256 must be str: {manifest}",
                    )
                    self.assertRegex(
                        manifest_sha256,
                        _HEX64_RE,
                        f"manifest_sha256 must be 64 hex chars: {manifest}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchor_compat_endpoint(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port)
                conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                try:
                    # 1. Fetch GET /api/v1/anchors to grab a known anchor_id
                    st_anchors, anchors_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors",
                    )
                    self.assertEqual(
                        st_anchors,
                        200,
                        f"Unexpected GET /api/v1/anchors response: {anchors_res}",
                    )
                    self.assertIsInstance(anchors_res, dict)

                    anchors = anchors_res.get("anchors")
                    self.assertIsInstance(
                        anchors,
                        list,
                        f"anchors must be list: {anchors_res}",
                    )
                    self.assertGreaterEqual(
                        len(anchors),
                        1,
                        f"Expected at least one anchor: {anchors_res}",
                    )
                    first_anchor = anchors[0]
                    self.assertIsInstance(
                        first_anchor,
                        dict,
                        f"First anchor entry must be dict: {first_anchor}",
                    )
                    anchor_id = first_anchor.get("anchor_id")
                    self.assertIsInstance(
                        anchor_id,
                        str,
                        f"anchor_id must be str: {first_anchor}",
                    )
                    self.assertTrue(
                        anchor_id.strip(),
                        f"anchor_id must be non-empty: {first_anchor}",
                    )
                    q_aid = quote(anchor_id, safe="")

                    # 2. Check compatibility with chromium -> 200, compatible is True, anchor_found is True
                    st_compat_ok, compat_ok = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/anchors/compat?anchor_id={q_aid}&engine=chromium",
                    )
                    self.assertEqual(
                        st_compat_ok,
                        200,
                        f"Unexpected GET /api/v1/anchors/compat (chromium) response: {compat_ok}",
                    )
                    self.assertIsInstance(compat_ok, dict)
                    self.assertIs(
                        compat_ok.get("compatible"),
                        True,
                        f"Expected compatible is True for chromium: {compat_ok}",
                    )
                    self.assertIs(
                        compat_ok.get("anchor_found"),
                        True,
                        f"Expected anchor_found is True for known anchor: {compat_ok}",
                    )

                    # 3. Check compatibility with unknown engine -> 200, compatible is False
                    st_compat_bad, compat_bad = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/anchors/compat?anchor_id={q_aid}&engine=unknown",
                    )
                    self.assertEqual(
                        st_compat_bad,
                        200,
                        f"Unexpected GET /api/v1/anchors/compat (unknown) response: {compat_bad}",
                    )
                    self.assertIsInstance(compat_bad, dict)
                    self.assertIs(
                        compat_bad.get("compatible"),
                        False,
                        f"Expected compatible is False for unknown engine: {compat_bad}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
