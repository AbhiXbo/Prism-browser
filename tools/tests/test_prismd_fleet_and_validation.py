# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Validation & Fleet Summary Tests."""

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


class TestPrismdFleetAndValidation(unittest.TestCase):
    def test_01_profile_validation_endpoint(self) -> None:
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
                            "name": "Validation-Win11",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Validate existing profile: GET /api/v1/profiles/<id>/validate -> 200
                    encoded_pid = quote(pid, safe="")
                    st_val, validation = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/validate",
                    )
                    self.assertEqual(
                        st_val,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/validate response: {validation}",
                    )
                    self.assertIsInstance(validation, dict)
                    self.assertIs(
                        validation.get("valid"),
                        True,
                        f"Expected valid is True: {validation}",
                    )
                    self.assertEqual(
                        validation.get("profile_id"),
                        pid,
                        f"Expected profile_id == {pid}: {validation}",
                    )
                    self.assertEqual(
                        validation.get("errors"),
                        [],
                        f"Expected empty errors list: {validation}",
                    )

                    # 3. Validate missing profile: GET /api/v1/profiles/missing-prof/validate -> 404
                    st_404, missing = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/missing-prof/validate",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for missing profile id, got {st_404}: {missing}",
                    )
                    self.assertIsInstance(missing, dict)
                    self.assertIn("error", missing)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_fleet_summary_endpoint(self) -> None:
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
                            "name": "FleetSummary-Win11",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Create a snapshot for the profile
                    encoded_pid = quote(pid, safe="")
                    st_snap, snap = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "fleet-summary-check"},
                    )
                    self.assertEqual(st_snap, 201, f"Snapshot creation failed: {snap}")
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(snapshot_id, f"Missing snapshot_id in response: {snap}")

                    # 3. Fetch fleet summary: GET /api/v1/fleet/summary -> 200
                    st_sum, summary = _request_json(conn, "GET", "/api/v1/fleet/summary")
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/fleet/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    for field in (
                        "total_profiles",
                        "total_snapshots",
                        "running_profiles",
                        "active_relays",
                    ):
                        val = summary.get(field)
                        self.assertIsInstance(val, int, f"{field} must be int: {summary}")
                        self.assertNotIsInstance(val, bool, f"{field} must not be bool: {summary}")

                    self.assertGreaterEqual(
                        summary["total_profiles"],
                        1,
                        f"Expected total_profiles >= 1: {summary}",
                    )
                    self.assertGreaterEqual(
                        summary["total_snapshots"],
                        1,
                        f"Expected total_snapshots >= 1: {summary}",
                    )
                    self.assertEqual(
                        summary["running_profiles"],
                        0,
                        f"Expected running_profiles == 0: {summary}",
                    )
                    self.assertEqual(
                        summary["active_relays"],
                        0,
                        f"Expected active_relays == 0: {summary}",
                    )

                    by_engine_flavor = summary.get("by_engine_flavor")
                    self.assertIsInstance(
                        by_engine_flavor,
                        dict,
                        f"by_engine_flavor must be dict: {summary}",
                    )
                    self.assertIn(
                        "chromium",
                        by_engine_flavor,
                        f"Expected 'chromium' in by_engine_flavor: {summary}",
                    )
                    chromium_count = by_engine_flavor["chromium"]
                    self.assertIsInstance(
                        chromium_count,
                        int,
                        f"by_engine_flavor['chromium'] must be int: {summary}",
                    )
                    self.assertNotIsInstance(
                        chromium_count,
                        bool,
                        f"by_engine_flavor['chromium'] must not be bool: {summary}",
                    )
                    self.assertGreaterEqual(
                        chromium_count,
                        1,
                        f"Expected by_engine_flavor['chromium'] >= 1: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
