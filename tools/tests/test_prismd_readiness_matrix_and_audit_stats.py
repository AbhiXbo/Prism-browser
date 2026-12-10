# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Readiness Matrix & Audit Log Stats Tests."""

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


class TestPrismdReadinessMatrixAndAuditStats(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_number(self, value: object, field: str, payload: dict) -> float:
        self.assertIsInstance(value, (int, float), f"{field} must be numeric: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return float(value)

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

    def test_01_fleet_readiness_matrix(self) -> None:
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
                    # 1. Create profile 1 bound to "real-windows11-rtx4070-us"
                    self._create_profile(
                        conn,
                        "Readiness-Profile-1",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Create profile 2 bound to an unknown anchor
                    self._create_profile(
                        conn,
                        "Readiness-Profile-2",
                        "unknown-readiness-anchor-999",
                    )

                    # 3. Query GET /api/v1/fleet/readiness-matrix
                    st_matrix, matrix, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/readiness-matrix",
                    )
                    self.assertEqual(
                        st_matrix,
                        200,
                        f"Unexpected GET /api/v1/fleet/readiness-matrix response: {matrix}",
                    )
                    self.assertIsInstance(matrix, dict)

                    total_active_profiles = self._assert_non_bool_int(
                        matrix.get("total_active_profiles"),
                        "total_active_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        total_active_profiles,
                        2,
                        f"Expected total_active_profiles == 2: {matrix}",
                    )

                    ready_profiles = self._assert_non_bool_int(
                        matrix.get("ready_profiles"),
                        "ready_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        ready_profiles,
                        1,
                        f"Expected ready_profiles == 1: {matrix}",
                    )

                    blocked_profiles = self._assert_non_bool_int(
                        matrix.get("blocked_profiles"),
                        "blocked_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        blocked_profiles,
                        1,
                        f"Expected blocked_profiles == 1: {matrix}",
                    )

                    readiness_pct = self._assert_non_bool_number(
                        matrix.get("readiness_pct"),
                        "readiness_pct",
                        matrix,
                    )
                    self.assertLess(
                        abs(readiness_pct - 50.0),
                        0.01,
                        f"Expected readiness_pct within 0.01 of 50.0, got {readiness_pct}: {matrix}",
                    )

                    blocked_profile_ids = matrix.get("blocked_profile_ids")
                    self.assertIsInstance(
                        blocked_profile_ids,
                        list,
                        f"blocked_profile_ids must be list: {matrix}",
                    )
                    self.assertEqual(
                        len(blocked_profile_ids),
                        1,
                        f"Expected len(blocked_profile_ids) == 1: {matrix}",
                    )

                    blocker_counts = matrix.get("blocker_counts")
                    self.assertIsInstance(
                        blocker_counts,
                        dict,
                        f"blocker_counts must be dict: {matrix}",
                    )
                    self.assertIn(
                        "ANCHOR_NOT_FOUND",
                        blocker_counts,
                        f"Expected 'ANCHOR_NOT_FOUND' in blocker_counts: {matrix}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_audit_logs_stats(self) -> None:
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
                    # Generate at least one audit log event before querying stats
                    self._create_profile(
                        conn,
                        "Audit-Stats-Profile-1",
                        "real-windows11-rtx4070-us",
                    )

                    st_stats, stats, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/stats",
                    )
                    self.assertEqual(
                        st_stats,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/stats response: {stats}",
                    )
                    self.assertIsInstance(stats, dict)

                    self.assertIs(
                        stats.get("chain_valid"),
                        True,
                        f"Expected chain_valid is True: {stats}",
                    )

                    total_entries = self._assert_non_bool_int(
                        stats.get("total_entries"),
                        "total_entries",
                        stats,
                    )
                    self.assertGreaterEqual(
                        total_entries,
                        1,
                        f"Expected total_entries >= 1: {stats}",
                    )

                    distinct_days = self._assert_non_bool_int(
                        stats.get("distinct_days"),
                        "distinct_days",
                        stats,
                    )
                    self.assertGreaterEqual(
                        distinct_days,
                        1,
                        f"Expected distinct_days >= 1: {stats}",
                    )

                    distinct_event_types = self._assert_non_bool_int(
                        stats.get("distinct_event_types"),
                        "distinct_event_types",
                        stats,
                    )
                    self.assertGreaterEqual(
                        distinct_event_types,
                        1,
                        f"Expected distinct_event_types >= 1: {stats}",
                    )

                    most_frequent_event = stats.get("most_frequent_event")
                    self.assertIsInstance(
                        most_frequent_event,
                        str,
                        f"most_frequent_event must be str: {stats}",
                    )
                    self.assertTrue(
                        bool(most_frequent_event),
                        f"most_frequent_event must be non-empty: {stats}",
                    )

                    by_day = stats.get("by_day")
                    self.assertIsInstance(
                        by_day,
                        dict,
                        f"by_day must be dict: {stats}",
                    )

                    by_event_type = stats.get("by_event_type")
                    self.assertIsInstance(
                        by_event_type,
                        dict,
                        f"by_event_type must be dict: {stats}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_readiness_matrix_and_audit_stats_endpoints(self) -> None:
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
                    "/api/v1/fleet/readiness-matrix",
                    "/api/v1/audit-logs/stats",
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
