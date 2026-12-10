# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.11 — Live prismd Bulk Proxy Parse & Engine Verify-All Tests."""

from __future__ import annotations

import http.client
import json
import os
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


class TestPrismdBulkProxyAndVerify(unittest.TestCase):
    def test_01_proxies_bulk_parse(self) -> None:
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
                    raw_proxies = "\n".join(
                        [
                            "socks5://u:p@1.2.3.4:1080",
                            "5.6.7.8:8080:user2:pass2",
                            "# comment",
                            "bad_line",
                        ]
                    )
                    status, res = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/bulk-parse",
                        {"raw": raw_proxies},
                    )
                    self.assertEqual(status, 200)
                    self.assertEqual(res["count"], 2)
                    self.assertEqual(res["skipped_lines"], 1)
                    if "proxies" in res:
                        self.assertEqual(len(res["proxies"]), 2)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_engines_verify_all_detects_tampering(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            eng_bin = Path(td) / "prism-chromium-verify-test"
            eng_bin.write_text("#!/bin/sh\nsleep 15\n", encoding="utf-8")
            os.chmod(eng_bin, 0o755)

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
                    # 1. Register engine binary -> 201
                    reg_status, reg = _request_json(
                        conn,
                        "POST",
                        "/api/v1/engines/register",
                        {
                            "engine": "chromium",
                            "version": "M159-verify-test",
                            "binary_path": str(eng_bin),
                        },
                    )
                    self.assertEqual(reg_status, 201)
                    self.assertTrue(reg["registered"])
                    self.assertTrue(reg["integrity_valid"])

                    # 2. Verify all registered engines -> total=1, valid=1, tampered=0
                    status_ok, ver_ok = _request_json(conn, "GET", "/api/v1/engines/verify-all")
                    self.assertEqual(status_ok, 200)
                    self.assertEqual(ver_ok["total"], 1)
                    self.assertEqual(ver_ok["valid"], 1)
                    self.assertEqual(ver_ok["tampered"], 0)

                    # 3. Modify the registered binary on disk
                    with eng_bin.open("a", encoding="utf-8") as f:
                        f.write("# tampered\n")

                    # 4. Verify all registered engines again -> valid=0, tampered=1
                    status_bad, ver_bad = _request_json(conn, "GET", "/api/v1/engines/verify-all")
                    self.assertIn(status_bad, (200, 409))
                    self.assertEqual(ver_bad["total"], 1)
                    self.assertEqual(ver_bad["valid"], 0)
                    self.assertEqual(ver_bad["tampered"], 1)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
