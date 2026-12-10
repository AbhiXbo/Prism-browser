# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Export Plan & Fleet Timeline Tests."""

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


class TestPrismdExportPlanAndTimeline(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_profile_export_plan_and_not_found(self) -> None:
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
                    # 1. Create a profile bound to real-windows11-rtx4070-us
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "ExportPlan-Source-Win11",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_prof,
                        201,
                        f"Profile creation failed: {prof}",
                    )
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Create a snapshot for the profile
                    encoded_pid = quote(pid, safe="")
                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "pre-export-snapshot"},
                    )
                    self.assertEqual(
                        st_snap,
                        201,
                        f"Snapshot creation failed: {snap}",
                    )
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(
                        snapshot_id,
                        f"Missing snapshot_id in response: {snap}",
                    )

                    # 3. Request export plan (default: include_snapshots=true)
                    st_plan, plan, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/export-plan",
                    )
                    self.assertEqual(
                        st_plan,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/export-plan response: {plan}",
                    )
                    self.assertIsInstance(plan, dict)

                    self.assertIs(
                        plan.get("include_snapshots"),
                        True,
                        f"Expected include_snapshots == True: {plan}",
                    )

                    snapshot_count = self._assert_non_bool_int(
                        plan.get("snapshot_count"),
                        "snapshot_count",
                        plan,
                    )
                    self.assertEqual(
                        snapshot_count,
                        1,
                        f"Expected snapshot_count == 1: {plan}",
                    )

                    self.assertEqual(
                        plan.get("encryption_cipher"),
                        "AES-256-GCM",
                        f"Expected encryption_cipher == 'AES-256-GCM': {plan}",
                    )

                    estimated_payload_bytes = self._assert_non_bool_int(
                        plan.get("estimated_payload_bytes"),
                        "estimated_payload_bytes",
                        plan,
                    )
                    self.assertGreater(
                        estimated_payload_bytes,
                        512,
                        f"Expected estimated_payload_bytes > 512: {plan}",
                    )

                    # 4. Request export plan with ?include_snapshots=false
                    st_no_snap, plan_no_snap, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/export-plan?include_snapshots=false",
                    )
                    self.assertEqual(
                        st_no_snap,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/export-plan?include_snapshots=false response: {plan_no_snap}",
                    )
                    self.assertIsInstance(plan_no_snap, dict)

                    self.assertIs(
                        plan_no_snap.get("include_snapshots"),
                        False,
                        f"Expected include_snapshots == False: {plan_no_snap}",
                    )

                    no_snap_count = self._assert_non_bool_int(
                        plan_no_snap.get("snapshot_count"),
                        "snapshot_count",
                        plan_no_snap,
                    )
                    self.assertEqual(
                        no_snap_count,
                        0,
                        f"Expected snapshot_count == 0: {plan_no_snap}",
                    )

                    warnings = plan_no_snap.get("warnings")
                    self.assertIsInstance(
                        warnings,
                        list,
                        f"warnings must be list: {plan_no_snap}",
                    )
                    self.assertTrue(
                        len(warnings) > 0,
                        f"Expected non-empty warnings when include_snapshots=false: {plan_no_snap}",
                    )

                    # 5. Unknown profile ID must return 404
                    st_404, missing, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/prof-unknown-export-plan-404/export-plan",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for unknown profile ID, got {st_404}: {missing}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_fleet_timeline(self) -> None:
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
                    # 1. Perform a mutation to ensure at least one fleet timeline event is recorded
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Timeline-Profile-Win11",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_prof,
                        201,
                        f"Profile creation failed: {prof}",
                    )

                    # 2. Query GET /api/v1/fleet/timeline?limit=5
                    st_tl, timeline, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/timeline?limit=5",
                    )
                    self.assertEqual(
                        st_tl,
                        200,
                        f"Unexpected GET /api/v1/fleet/timeline?limit=5 response: {timeline}",
                    )
                    self.assertIsInstance(timeline, dict)

                    self.assertIs(
                        timeline.get("chain_valid"),
                        True,
                        f"Expected chain_valid is True: {timeline}",
                    )

                    total_events = self._assert_non_bool_int(
                        timeline.get("total_events"),
                        "total_events",
                        timeline,
                    )
                    self.assertGreaterEqual(
                        total_events,
                        1,
                        f"Expected total_events >= 1: {timeline}",
                    )

                    returned_events = self._assert_non_bool_int(
                        timeline.get("returned_events"),
                        "returned_events",
                        timeline,
                    )
                    self.assertGreaterEqual(
                        returned_events,
                        1,
                        f"Expected returned_events >= 1: {timeline}",
                    )
                    self.assertLessEqual(
                        returned_events,
                        5,
                        f"Expected returned_events <= 5: {timeline}",
                    )

                    events = timeline.get("events")
                    self.assertIsInstance(
                        events,
                        list,
                        f"events must be list: {timeline}",
                    )
                    self.assertEqual(
                        len(events),
                        returned_events,
                        f"Expected len(events) == returned_events: {timeline}",
                    )

                    for event in events:
                        self.assertIsInstance(
                            event,
                            dict,
                            f"Each event must be dict: {event}",
                        )
                        for field in ("timestamp", "event_type", "hash_prefix"):
                            self.assertIn(
                                field,
                                event,
                                f"Event missing '{field}': {event}",
                            )
                            self.assertTrue(
                                event.get(field),
                                f"Event field '{field}' must be non-empty: {event}",
                            )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_export_plan_and_timeline_endpoints(self) -> None:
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

                endpoints = (
                    "/api/v1/profiles/prof-security-check/export-plan",
                    "/api/v1/fleet/timeline?limit=5",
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
