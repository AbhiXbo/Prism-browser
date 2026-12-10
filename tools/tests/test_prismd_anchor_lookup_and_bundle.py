# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.14 — Live prismd Anchor Lookup & Profile Bundle Tests."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path
from urllib.parse import quote

ROOT = Path(__file__).resolve().parent.parent.parent
PRISMD = ROOT / "daemon" / "prismd"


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


class TestPrismdAnchorLookupAndBundle(unittest.TestCase):
    def test_01_anchor_os_filter_and_lookup(self) -> None:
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
                    # 1. Filtered anchor listing: GET /api/v1/anchors?os=windows
                    status, data = _request_json(conn, "GET", "/api/v1/anchors?os=windows")
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/anchors?os=windows response: {data}",
                    )
                    self.assertIsInstance(data, dict)
                    self.assertIn("count", data)
                    self.assertIsInstance(data["count"], int)
                    self.assertGreaterEqual(data["count"], 1)

                    anchors = data.get("anchors")
                    self.assertIsInstance(anchors, list)
                    self.assertEqual(len(anchors), data["count"])

                    for idx, entry in enumerate(anchors):
                        self.assertIsInstance(entry, dict, f"Anchor entry {idx} is not an object")
                        self.assertEqual(
                            entry.get("os_family"),
                            "windows",
                            f"Anchor entry {idx} did not match os=windows filter: {entry}",
                        )
                        anchor_id = entry.get("anchor_id")
                        self.assertIsInstance(anchor_id, str)
                        self.assertTrue(anchor_id.strip())

                    # 2. Single anchor lookup by ID: GET /api/v1/anchors/<first_id>
                    first_id = anchors[0]["anchor_id"]
                    encoded_id = quote(first_id, safe="")
                    status_one, detail = _request_json(conn, "GET", f"/api/v1/anchors/{encoded_id}")
                    self.assertEqual(
                        status_one,
                        200,
                        f"Unexpected GET /api/v1/anchors/{first_id} response: {detail}",
                    )
                    self.assertIsInstance(detail, dict)
                    anchor_obj = detail.get("anchor", detail)
                    self.assertIsInstance(anchor_obj, dict)
                    self.assertEqual(anchor_obj.get("anchor_id"), first_id)
                    self.assertEqual(anchor_obj.get("os_family"), "windows")

                    # 3. Unknown anchor ID returns 404
                    status_404, missing = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/nonexistent-anchor-id-does-not-exist",
                    )
                    self.assertEqual(
                        status_404,
                        404,
                        f"Expected 404 for unknown anchor ID, got {status_404}: {missing}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_profile_bundle_export_and_sha256(self) -> None:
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
                    # 1. Create a profile first
                    status_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        payload={
                            "name": "Bundle-Win11",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        status_create,
                        201,
                        f"Unexpected POST /api/v1/profiles response: {prof}",
                    )
                    pid = prof.get("id")
                    self.assertIsInstance(pid, str)
                    self.assertTrue(pid.strip())

                    # 2. Fetch profile bundle: GET /api/v1/profiles/<pid>/bundle
                    status_bundle, res = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{quote(pid, safe='')}/bundle",
                    )
                    self.assertEqual(
                        status_bundle,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/bundle response: {res}",
                    )
                    self.assertIsInstance(res, dict)

                    sha256 = res.get("sha256")
                    self.assertIsInstance(sha256, str, f"Missing string 'sha256' in {res}")
                    self.assertRegex(
                        sha256,
                        r"^[0-9a-fA-F]{64}$",
                        f"Expected 64-char hex sha256, got: {sha256!r}",
                    )

                    self.assertIn("bundle", res, f"Missing 'bundle' field in {res}")
                    bundle = res["bundle"]
                    bundle_text = bundle if isinstance(bundle, str) else json.dumps(bundle)
                    self.assertIn(
                        pid,
                        bundle_text,
                        f"Expected bundle to contain profile ID {pid!r}, got: {bundle!r}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
