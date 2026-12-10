# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.12 — Live prismd Profile Metadata & Diagnostics Tests."""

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


class TestPrismdMetaAndDiagnostics(unittest.TestCase):
    def test_01_profile_meta_persists_across_restart(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            # 1. Start prismd, create a profile, and attach metadata via POST /api/v1/profiles/<id>/meta
            port1 = _free_port()
            proc1 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port1), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port1)
                conn1 = http.client.HTTPConnection("127.0.0.1", port1, timeout=5)
                try:
                    create_status, prof = _request_json(
                        conn1,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Meta-Persist-Profile",
                            "anchor_id": "windows-11-rtx5090",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(create_status, 201)
                    profile_id = prof["id"]
                    self.assertTrue(profile_id.startswith("prof-"))

                    meta_payload = {
                        "group_name": "ecom",
                        "tags_csv": "us,vip",
                        "notes": "primary",
                    }
                    post_status, post_res = _request_json(
                        conn1,
                        "POST",
                        f"/api/v1/profiles/{profile_id}/meta",
                        meta_payload,
                    )
                    self.assertEqual(post_status, 200, f"Unexpected POST meta response: {post_res}")
                finally:
                    conn1.close()
            finally:
                proc1.terminate()
                proc1.wait(timeout=5)

            # 2. Restart prismd on the same data_dir and verify metadata persisted
            port2 = _free_port()
            proc2 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port2), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port2)
                conn2 = http.client.HTTPConnection("127.0.0.1", port2, timeout=5)
                try:
                    get_status, meta = _request_json(
                        conn2,
                        "GET",
                        f"/api/v1/profiles/{profile_id}/meta",
                    )
                    self.assertEqual(get_status, 200, f"Unexpected GET meta response: {meta}")
                    self.assertEqual(meta["group_name"], "ecom")
                    self.assertEqual(meta["tags_csv"], "us,vip")
                    self.assertEqual(meta["notes"], "primary")
                finally:
                    conn2.close()
            finally:
                proc2.terminate()
                proc2.wait(timeout=5)

    def test_02_diagnostics_endpoint(self) -> None:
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
                    status, diag = _request_json(conn, "GET", "/api/v1/diagnostics")
                    self.assertEqual(status, 200, f"Unexpected diagnostics response: {diag}")
                    self.assertIs(diag["overall_ok"], True)
                    self.assertIs(diag["audit_chain_valid"], True)
                    self.assertEqual(diag["engine_modules"], 35)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
