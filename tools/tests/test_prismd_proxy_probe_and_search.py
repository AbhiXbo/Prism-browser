# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.10 — Live prismd Profile Search & Proxy Probe Tests."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import threading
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


class TestPrismdProxyProbeAndSearch(unittest.TestCase):
    def test_01_profiles_search_and_engine_query_filtering(self) -> None:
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
                    seed_profiles = [
                        {
                            "name": "Mac-Gecko-Studio",
                            "anchor_id": "macos-15-m3pro",
                            "engine_flavor": "gecko",
                        },
                        {
                            "name": "Studio-Alpha",
                            "anchor_id": "macos-14-m2",
                            "engine_flavor": "gecko",
                        },
                        {
                            "name": "Mac-Chromium-Work",
                            "anchor_id": "macos-15-m4max",
                            "engine_flavor": "chromium",
                        },
                        {
                            "name": "Win-Gecko-QA",
                            "anchor_id": "windows-11-rtx5090",
                            "engine_flavor": "gecko",
                        },
                        {
                            "name": "Linux-Chromium-Dev",
                            "anchor_id": "linux-desktop-x64",
                            "engine_flavor": "chromium",
                        },
                    ]
                    for spec in seed_profiles:
                        status, created = _request_json(conn, "POST", "/api/v1/profiles", spec)
                        self.assertEqual(status, 201)
                        self.assertTrue(created["id"].startswith("prof-"))

                    # Unfiltered listing returns all seeded profiles
                    status, all_res = _request_json(conn, "GET", "/api/v1/profiles")
                    self.assertEqual(status, 200)
                    self.assertEqual(all_res["count"], 5)
                    self.assertEqual(len(all_res["profiles"]), 5)

                    # Combined search=mac & engine=gecko matches both name and anchor_id hits
                    status, filtered = _request_json(
                        conn, "GET", "/api/v1/profiles?search=mac&engine=gecko"
                    )
                    self.assertEqual(status, 200)
                    self.assertEqual(filtered["count"], 2)
                    names = sorted(p["name"] for p in filtered["profiles"])
                    self.assertEqual(names, ["Mac-Gecko-Studio", "Studio-Alpha"])
                    for prof in filtered["profiles"]:
                        self.assertEqual(prof["engine_flavor"], "gecko")

                    # Search-only filter matches across both engines
                    status, mac_only = _request_json(conn, "GET", "/api/v1/profiles?search=mac")
                    self.assertEqual(status, 200)
                    self.assertEqual(mac_only["count"], 3)
                    self.assertEqual(
                        sorted(p["name"] for p in mac_only["profiles"]),
                        ["Mac-Chromium-Work", "Mac-Gecko-Studio", "Studio-Alpha"],
                    )

                    # Engine-only filter returns only chromium profiles
                    status, chr_only = _request_json(
                        conn, "GET", "/api/v1/profiles?engine=chromium"
                    )
                    self.assertEqual(status, 200)
                    self.assertEqual(chr_only["count"], 2)
                    self.assertEqual(
                        sorted(p["name"] for p in chr_only["profiles"]),
                        ["Linux-Chromium-Dev", "Mac-Chromium-Work"],
                    )

                    # Non-matching query returns an empty result set cleanly
                    status, empty_res = _request_json(
                        conn, "GET", "/api/v1/profiles?search=nonexistent-xyz&engine=gecko"
                    )
                    self.assertEqual(status, 200)
                    self.assertEqual(empty_res["count"], 0)
                    self.assertEqual(empty_res["profiles"], [])
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxy_probe_live_listener_and_closed_port(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        # 1. Start a live loopback TCP listener
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("127.0.0.1", 0))
        listener.listen(4)
        listener.settimeout(5.0)
        live_port = int(listener.getsockname()[1])

        def _accept_once() -> None:
            try:
                cli, _ = listener.accept()
                cli.close()
            except OSError:
                pass

        accept_thread = threading.Thread(target=_accept_once, daemon=True)
        accept_thread.start()

        # 2. Obtain a guaranteed-closed loopback port
        closed_port = _free_port()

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
                    # Live TCP listener -> 200 & reachable == True
                    status_live, res_live = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/probe",
                        {
                            "host": "127.0.0.1",
                            "port": live_port,
                            "timeout_ms": 1500,
                        },
                    )
                    self.assertEqual(status_live, 200)
                    self.assertIs(res_live["reachable"], True)
                    if "latency_ms" in res_live:
                        self.assertIsInstance(res_live["latency_ms"], (int, float))
                        self.assertGreaterEqual(res_live["latency_ms"], 0)

                    # Closed TCP port -> 200 & reachable == False
                    status_closed, res_closed = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/probe",
                        {
                            "host": "127.0.0.1",
                            "port": closed_port,
                            "timeout_ms": 1000,
                        },
                    )
                    self.assertEqual(status_closed, 200)
                    self.assertIs(res_closed["reachable"], False)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)
                listener.close()
                accept_thread.join(timeout=2.0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
