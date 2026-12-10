# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.16 — Live prismd Snapshot Lookup & Proxy Relay Summary Tests."""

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


class TestPrismdSnapshotsAndRelays(unittest.TestCase):
    def test_01_snapshot_lookup_and_not_found(self) -> None:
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
                    st_prof, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "SnapshotLookup-Win11",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    profile_id = str(prof.get("id", ""))
                    self.assertTrue(
                        profile_id.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Create a snapshot for the profile
                    encoded_pid = quote(profile_id, safe="")
                    st_snap, snap = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "pre-session-check"},
                    )
                    self.assertEqual(st_snap, 201, f"Snapshot creation failed: {snap}")
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(snapshot_id, f"Missing snapshot_id in response: {snap}")
                    self.assertEqual(snap.get("profile_id"), profile_id)

                    # 3. Single snapshot lookup: GET /api/v1/profiles/<id>/snapshots/<sid> -> 200
                    encoded_sid = quote(snapshot_id, safe="")
                    st_one, detail = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/{encoded_sid}",
                    )
                    self.assertEqual(
                        st_one,
                        200,
                        f"Unexpected GET /api/v1/profiles/{profile_id}/snapshots/{snapshot_id} response: {detail}",
                    )
                    self.assertIsInstance(detail, dict)
                    snap_obj = detail.get("snapshot", detail)
                    self.assertIsInstance(snap_obj, dict)
                    self.assertEqual(snap_obj.get("snapshot_id"), snapshot_id)
                    self.assertEqual(snap_obj.get("profile_id"), profile_id)

                    # 4. Missing snapshot lookup: GET /api/v1/profiles/<id>/snapshots/missing-snap -> 404
                    st_404, missing = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/missing-snap",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for missing snapshot id, got {st_404}: {missing}",
                    )
                    self.assertIsInstance(missing, dict)
                    self.assertIn("error", missing)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxy_relay_summary_endpoint(self) -> None:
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
                    # Fetch proxy relay summary with no relays active: GET /api/v1/proxies/summary -> 200
                    st_sum, summary = _request_json(conn, "GET", "/api/v1/proxies/summary")
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/proxies/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    for field in ("total_active", "http_count", "socks5_count"):
                        val = summary.get(field)
                        self.assertIsInstance(val, int, f"{field} must be int: {summary}")
                        self.assertNotIsInstance(val, bool, f"{field} must not be bool: {summary}")
                        self.assertEqual(val, 0, f"Expected {field} == 0 when no relays active: {summary}")

                    profile_ids = summary.get("profile_ids")
                    self.assertIsInstance(profile_ids, list, f"profile_ids must be list: {summary}")
                    self.assertEqual(profile_ids, [], f"Expected empty profile_ids when no relays active: {summary}")
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
