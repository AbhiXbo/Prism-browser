# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Readiness & Bundle Verify Tests."""

from __future__ import annotations

import hashlib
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


class TestPrismdReadinessAndVerify(unittest.TestCase):
    def test_01_readiness_endpoint(self) -> None:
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
                    status, data = _request_json(
                        conn,
                        "GET",
                        "/api/v1/readiness",
                    )
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/readiness response: {data}",
                    )
                    self.assertIsInstance(data, dict)

                    self.assertIs(
                        data.get("ready"),
                        True,
                        f"Expected ready is True: {data}",
                    )
                    self.assertIs(
                        data.get("audit_chain_valid"),
                        True,
                        f"Expected audit_chain_valid is True: {data}",
                    )

                    anchor_count = data.get("anchor_count")
                    self.assertIsInstance(
                        anchor_count,
                        int,
                        f"anchor_count must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        anchor_count,
                        bool,
                        f"anchor_count must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        anchor_count,
                        1,
                        f"Expected anchor_count >= 1: {data}",
                    )

                    self.assertEqual(
                        data.get("issues"),
                        [],
                        f"Expected issues == []: {data}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_bundle_verify_endpoint(self) -> None:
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
                    bundle_json = '{"id":"prof-test"}'
                    expected_sha256 = hashlib.sha256(b'{"id":"prof-test"}').hexdigest()

                    st_ok, data_ok = _request_json(
                        conn,
                        "POST",
                        "/api/v1/bundles/verify",
                        {
                            "bundle_json": bundle_json,
                            "expected_sha256": expected_sha256,
                        },
                    )
                    self.assertEqual(
                        st_ok,
                        200,
                        f"Unexpected POST /api/v1/bundles/verify (valid) response: {data_ok}",
                    )
                    self.assertIsInstance(data_ok, dict)
                    self.assertIs(
                        data_ok.get("valid"),
                        True,
                        f"Expected valid is True: {data_ok}",
                    )

                    st_bad, data_bad = _request_json(
                        conn,
                        "POST",
                        "/api/v1/bundles/verify",
                        {
                            "bundle_json": bundle_json,
                            "expected_sha256": "0" * 64,
                        },
                    )
                    self.assertEqual(
                        st_bad,
                        200,
                        f"Unexpected POST /api/v1/bundles/verify (invalid) response: {data_bad}",
                    )
                    self.assertIsInstance(data_bad, dict)
                    self.assertIs(
                        data_bad.get("valid"),
                        False,
                        f"Expected valid is False: {data_bad}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
