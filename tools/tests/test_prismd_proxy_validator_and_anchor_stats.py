# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Proxy Validator & Anchor Stats Tests."""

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


class TestPrismdProxyValidatorAndAnchorStats(unittest.TestCase):
    def test_01_proxy_validate_endpoint(self) -> None:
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
                    st_ok, data_ok = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/validate",
                        {"url": "socks5://alice:secret@proxy.example.net:1080"},
                    )
                    self.assertEqual(
                        st_ok,
                        200,
                        f"Unexpected POST /api/v1/proxies/validate (valid) response: {data_ok}",
                    )
                    self.assertIsInstance(data_ok, dict)
                    self.assertIs(
                        data_ok.get("valid"),
                        True,
                        f"Expected valid is True: {data_ok}",
                    )
                    self.assertEqual(
                        data_ok.get("scheme"),
                        "socks5",
                        f"Expected scheme == 'socks5': {data_ok}",
                    )
                    self.assertEqual(
                        data_ok.get("host"),
                        "proxy.example.net",
                        f"Expected host == 'proxy.example.net': {data_ok}",
                    )
                    proxy_port = data_ok.get("port")
                    self.assertIsInstance(
                        proxy_port,
                        int,
                        f"port must be int: {data_ok}",
                    )
                    self.assertNotIsInstance(
                        proxy_port,
                        bool,
                        f"port must not be bool: {data_ok}",
                    )
                    self.assertEqual(
                        proxy_port,
                        1080,
                        f"Expected port == 1080: {data_ok}",
                    )
                    self.assertIs(
                        data_ok.get("has_auth"),
                        True,
                        f"Expected has_auth is True: {data_ok}",
                    )

                    st_bad, data_bad = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/validate",
                        {"url": "ftp://bad-host:99999"},
                    )
                    self.assertEqual(
                        st_bad,
                        200,
                        f"Unexpected POST /api/v1/proxies/validate (invalid) response: {data_bad}",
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

    def test_02_anchors_stats_endpoint(self) -> None:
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
                        "/api/v1/anchors/stats",
                    )
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/anchors/stats response: {data}",
                    )
                    self.assertIsInstance(data, dict)

                    total_anchors = data.get("total_anchors")
                    self.assertIsInstance(
                        total_anchors,
                        int,
                        f"total_anchors must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        total_anchors,
                        bool,
                        f"total_anchors must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        1,
                        f"Expected total_anchors >= 1: {data}",
                    )

                    by_os_family = data.get("by_os_family")
                    self.assertIsInstance(
                        by_os_family,
                        dict,
                        f"by_os_family must be dict: {data}",
                    )
                    self.assertGreater(
                        len(by_os_family),
                        0,
                        f"Expected by_os_family to be non-empty: {data}",
                    )

                    unique_timezones = data.get("unique_timezones")
                    self.assertIsInstance(
                        unique_timezones,
                        int,
                        f"unique_timezones must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        unique_timezones,
                        bool,
                        f"unique_timezones must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        unique_timezones,
                        1,
                        f"Expected unique_timezones >= 1: {data}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
