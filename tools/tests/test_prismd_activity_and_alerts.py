# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Activity & Fleet Alerts Tests."""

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


def _request_raw(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
    extra_headers: dict[str, str] | None = None,
) -> tuple[int, str]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    if extra_headers:
        headers.update(extra_headers)
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    raw = resp.read().decode("utf-8", errors="replace")
    return resp.status, raw


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
) -> tuple[int, dict, str]:
    status, raw = _request_raw(conn, method, path, payload=payload)
    data = json.loads(raw) if raw else {}
    return status, data, raw


class TestPrismdActivityAndAlerts(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _create_profile(
        self,
        conn: http.client.HTTPConnection,
        name: str,
        anchor_id: str = "real-windows11-rtx4070-us",
    ) -> str:
        status, prof, _ = _request_json(
            conn,
            "POST",
            "/api/v1/profiles",
            {
                "name": name,
                "anchor_id": anchor_id,
            },
        )
        self.assertEqual(
            status,
            201,
            f"Profile '{name}' creation failed: {prof}",
        )
        pid = str(prof.get("id", ""))
        self.assertTrue(
            pid.startswith("prof-"),
            f"Unexpected profile id for '{name}': {prof}",
        )
        return pid

    def _create_snapshot(
        self,
        conn: http.client.HTTPConnection,
        profile_id: str,
        label: str,
    ) -> str:
        encoded_pid = quote(profile_id, safe="")
        status, snap, _ = _request_json(
            conn,
            "POST",
            f"/api/v1/profiles/{encoded_pid}/snapshots",
            {"label": label},
        )
        self.assertEqual(
            status,
            201,
            f"Snapshot '{label}' creation for '{profile_id}' failed: {snap}",
        )
        sid = str(snap.get("snapshot_id", ""))
        self.assertTrue(
            sid,
            f"Missing snapshot_id for '{label}': {snap}",
        )
        return sid

    def test_01_profile_activity(self) -> None:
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
                    # 1. Create a profile bound to real-windows11-rtx4070-us and take a snapshot
                    pid = self._create_profile(
                        conn,
                        "Activity-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    self._create_snapshot(conn, pid, "activity-snap-1")

                    # 2. Query GET /api/v1/profiles/<id>/activity?limit=10
                    encoded_pid = quote(pid, safe="")
                    st_act, activity, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/activity?limit=10",
                    )
                    self.assertEqual(
                        st_act,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/activity response: {activity}",
                    )
                    self.assertIsInstance(activity, dict)

                    self.assertEqual(
                        activity.get("profile_id"),
                        pid,
                        f"Expected profile_id == '{pid}': {activity}",
                    )

                    total_matching_events = self._assert_non_bool_int(
                        activity.get("total_matching_events"),
                        "total_matching_events",
                        activity,
                    )
                    self.assertGreaterEqual(
                        total_matching_events,
                        1,
                        f"Expected total_matching_events >= 1: {activity}",
                    )

                    returned_events = self._assert_non_bool_int(
                        activity.get("returned_events"),
                        "returned_events",
                        activity,
                    )
                    self.assertGreaterEqual(
                        returned_events,
                        1,
                        f"Expected returned_events >= 1: {activity}",
                    )

                    events = activity.get("events")
                    self.assertIsInstance(
                        events,
                        list,
                        f"events must be list: {activity}",
                    )
                    self.assertGreaterEqual(
                        len(events),
                        1,
                        f"Expected non-empty events list: {activity}",
                    )

                    # 3. Unknown profile ID must return HTTP 404
                    st_missing, missing_body = _request_raw(
                        conn,
                        "GET",
                        "/api/v1/profiles/prof-unknown-nonexistent-99999/activity?limit=10",
                    )
                    self.assertEqual(
                        st_missing,
                        404,
                        f"Expected 404 for unknown profile activity, got {st_missing}: {missing_body}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_fleet_alerts(self) -> None:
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
                    # 1. Create an unknown-anchor profile without snapshots
                    self._create_profile(
                        conn,
                        "FleetAlerts-UnknownAnchor",
                        "unknown-anchor-nonexistent",
                    )

                    # 2. Query GET /api/v1/fleet/alerts and verify status, counts, and alert codes
                    st_alerts, fleet_alerts, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/alerts",
                    )
                    self.assertEqual(
                        st_alerts,
                        200,
                        f"Unexpected GET /api/v1/fleet/alerts response: {fleet_alerts}",
                    )
                    self.assertIsInstance(fleet_alerts, dict)

                    self.assertEqual(
                        fleet_alerts.get("status"),
                        "warning",
                        f"Expected status == 'warning': {fleet_alerts}",
                    )

                    warning_count = self._assert_non_bool_int(
                        fleet_alerts.get("warning_count"),
                        "warning_count",
                        fleet_alerts,
                    )
                    self.assertGreaterEqual(
                        warning_count,
                        1,
                        f"Expected warning_count >= 1: {fleet_alerts}",
                    )

                    info_count = self._assert_non_bool_int(
                        fleet_alerts.get("info_count"),
                        "info_count",
                        fleet_alerts,
                    )
                    self.assertGreaterEqual(
                        info_count,
                        1,
                        f"Expected info_count >= 1: {fleet_alerts}",
                    )

                    total_alerts = self._assert_non_bool_int(
                        fleet_alerts.get("total_alerts"),
                        "total_alerts",
                        fleet_alerts,
                    )
                    self.assertGreaterEqual(
                        total_alerts,
                        2,
                        f"Expected total_alerts >= 2: {fleet_alerts}",
                    )

                    alerts = fleet_alerts.get("alerts")
                    self.assertIsInstance(
                        alerts,
                        list,
                        f"alerts must be list: {fleet_alerts}",
                    )
                    alert_codes = {
                        entry.get("code") if isinstance(entry, dict) else entry
                        for entry in alerts
                    }
                    self.assertIn(
                        "UNKNOWN_ANCHOR",
                        alert_codes,
                        f"Expected UNKNOWN_ANCHOR in alerts: {fleet_alerts}",
                    )
                    self.assertIn(
                        "NO_SNAPSHOTS",
                        alert_codes,
                        f"Expected NO_SNAPSHOTS in alerts: {fleet_alerts}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_activity_and_alerts_endpoints(self) -> None:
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

                setup_conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                try:
                    pid = self._create_profile(
                        setup_conn,
                        "SecurityGuard-Profile",
                        "real-windows11-rtx4070-us",
                    )
                finally:
                    setup_conn.close()

                encoded_pid = quote(pid, safe="")
                endpoints = (
                    f"/api/v1/profiles/{encoded_pid}/activity?limit=10",
                    "/api/v1/fleet/alerts",
                )
                for path in endpoints:
                    # Anti-DNS-rebinding: non-loopback Host header must return 403
                    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        st_host, raw_host = _request_raw(
                            conn,
                            "GET",
                            path,
                            extra_headers={"Host": "evil.example"},
                        )
                        self.assertEqual(
                            st_host,
                            403,
                            f"GET {path} with Host: evil.example returned {st_host}: {raw_host}",
                        )
                    finally:
                        conn.close()

                    # Anti-CSRF: Sec-Fetch-Site: cross-site must return 403
                    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        st_csrf, raw_csrf = _request_raw(
                            conn,
                            "GET",
                            path,
                            extra_headers={"Sec-Fetch-Site": "cross-site"},
                        )
                        self.assertEqual(
                            st_csrf,
                            403,
                            f"GET {path} with Sec-Fetch-Site: cross-site returned {st_csrf}: {raw_csrf}",
                        )
                    finally:
                        conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
