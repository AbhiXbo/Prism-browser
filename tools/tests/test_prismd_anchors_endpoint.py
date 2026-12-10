# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.12 — Live prismd Hardware Anchors Endpoint Tests."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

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


class TestPrismdAnchorsEndpoint(unittest.TestCase):
    def test_01_get_anchors_endpoint(self) -> None:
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
                    status, data = _request_json(conn, "GET", "/api/v1/anchors")
                    self.assertEqual(status, 200, f"Unexpected GET /api/v1/anchors response: {data}")
                    self.assertIsInstance(data, dict)
                    self.assertIn("count", data)
                    self.assertIsInstance(data["count"], int)
                    self.assertGreaterEqual(data["count"], 4)

                    anchors = data.get("anchors")
                    self.assertIsInstance(anchors, list)
                    self.assertEqual(len(anchors), data["count"])

                    for idx, entry in enumerate(anchors):
                        self.assertIsInstance(entry, dict, f"Anchor entry {idx} is not an object")
                        for field in ("anchor_id", "os_family", "gpu_renderer"):
                            val = entry.get(field)
                            self.assertIsInstance(
                                val,
                                str,
                                f"Anchor entry {idx} missing string field '{field}': {entry}",
                            )
                            self.assertTrue(
                                val.strip(),
                                f"Anchor entry {idx} has empty '{field}': {entry}",
                            )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
