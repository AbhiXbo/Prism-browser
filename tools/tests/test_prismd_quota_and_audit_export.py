# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Quota & Audit Log Export Tests."""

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


class TestPrismdQuotaAndAuditExport(unittest.TestCase):
    def test_01_fleet_quota_endpoint(self) -> None:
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
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Quota-Test-Profile",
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

                    status, data = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/quota",
                    )
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/fleet/quota response: {data}",
                    )
                    self.assertIsInstance(data, dict)
                    self.assertIs(
                        data.get("within_quota"),
                        True,
                        f"Expected within_quota is True: {data}",
                    )

                    profile_count = data.get("profile_count")
                    self.assertIsInstance(
                        profile_count,
                        int,
                        f"profile_count must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        profile_count,
                        bool,
                        f"profile_count must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        profile_count,
                        1,
                        f"Expected profile_count >= 1: {data}",
                    )

                    max_profiles = data.get("max_profiles")
                    self.assertIsInstance(
                        max_profiles,
                        int,
                        f"max_profiles must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        max_profiles,
                        bool,
                        f"max_profiles must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        max_profiles,
                        1,
                        f"Expected max_profiles >= 1: {data}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_audit_logs_export_endpoint(self) -> None:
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
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "AuditExport-Test-Profile",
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

                    status, data = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/export",
                    )
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/export response: {data}",
                    )
                    self.assertIsInstance(data, dict)

                    entry_count = data.get("entry_count")
                    self.assertIsInstance(
                        entry_count,
                        int,
                        f"entry_count must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        entry_count,
                        bool,
                        f"entry_count must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        entry_count,
                        1,
                        f"Expected entry_count >= 1: {data}",
                    )

                    self.assertIs(
                        data.get("chain_valid"),
                        True,
                        f"Expected chain_valid is True: {data}",
                    )

                    sha256 = data.get("sha256")
                    self.assertIsInstance(
                        sha256,
                        str,
                        f"sha256 must be str: {data}",
                    )
                    self.assertIsNotNone(
                        _HEX64_RE.match(sha256),
                        f"Expected 64-hex sha256: {data}",
                    )

                    ndjson = data.get("ndjson")
                    self.assertIsInstance(
                        ndjson,
                        str,
                        f"ndjson must be str: {data}",
                    )
                    self.assertGreater(
                        len(ndjson.strip()),
                        0,
                        f"Expected non-empty ndjson: {data}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
