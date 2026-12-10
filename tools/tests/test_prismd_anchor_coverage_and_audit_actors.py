# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Anchor Coverage & Audit Log Actors Tests."""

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


class TestPrismdAnchorCoverageAndAuditActors(unittest.TestCase):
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
        engine_flavor: str = "chromium",
        anchor_id: str = "real-windows11-rtx4070-us",
    ) -> str:
        status, prof, _ = _request_json(
            conn,
            "POST",
            "/api/v1/profiles",
            {
                "name": name,
                "anchor_id": anchor_id,
                "engine_flavor": engine_flavor,
            },
        )
        self.assertEqual(
            status,
            201,
            f"Profile '{name}' ({engine_flavor}) creation failed: {prof}",
        )
        pid = str(prof.get("id", ""))
        self.assertTrue(
            pid.startswith("prof-"),
            f"Unexpected profile id for '{name}': {prof}",
        )
        return pid

    def test_01_fleet_anchor_coverage(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/anchor-coverage on an empty fleet
                    st_empty, empty_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/anchor-coverage",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/anchor-coverage response: {empty_cov}",
                    )
                    self.assertIsInstance(empty_cov, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("total_profiles"),
                            "total_profiles",
                            empty_cov,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("profiles_with_valid_anchor"),
                            "profiles_with_valid_anchor",
                            empty_cov,
                        ),
                        0,
                        f"Expected profiles_with_valid_anchor == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("profiles_with_missing_anchor"),
                            "profiles_with_missing_anchor",
                            empty_cov,
                        ),
                        0,
                        f"Expected profiles_with_missing_anchor == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("unique_anchors_used"),
                            "unique_anchors_used",
                            empty_cov,
                        ),
                        0,
                        f"Expected unique_anchors_used == 0 on empty fleet: {empty_cov}",
                    )
                    empty_catalog_count = self._assert_non_bool_int(
                        empty_cov.get("catalog_anchor_count"),
                        "catalog_anchor_count",
                        empty_cov,
                    )
                    self.assertGreaterEqual(
                        empty_catalog_count,
                        174,
                        f"Expected catalog_anchor_count >= 174 on empty fleet: {empty_cov}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_cov.get("valid_coverage_pct"),
                        "valid_coverage_pct",
                        empty_cov,
                    )
                    self.assertLess(
                        abs(empty_pct - 0.0),
                        0.01,
                        f"Expected valid_coverage_pct == 0.0 on empty fleet: {empty_cov}",
                    )
                    empty_top = empty_cov.get("top_anchors")
                    self.assertIsInstance(
                        empty_top,
                        list,
                        f"top_anchors must be list: {empty_cov}",
                    )
                    self.assertEqual(
                        len(empty_top),
                        0,
                        f"Expected empty top_anchors list on empty fleet: {empty_cov}",
                    )

                    # 2. Populate fleet with profiles using real-windows11-rtx4070-us
                    self._create_profile(
                        conn,
                        "Anchor-Coverage-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "Anchor-Coverage-2",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    # 3. Query GET /api/v1/fleet/anchor-coverage on populated fleet
                    st_after, after_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/anchor-coverage",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/anchor-coverage response: {after_cov}",
                    )
                    self.assertIsInstance(after_cov, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_cov.get("total_profiles"),
                        "total_profiles",
                        after_cov,
                    )
                    valid_profiles = self._assert_non_bool_int(
                        after_cov.get("profiles_with_valid_anchor"),
                        "profiles_with_valid_anchor",
                        after_cov,
                    )
                    missing_profiles = self._assert_non_bool_int(
                        after_cov.get("profiles_with_missing_anchor"),
                        "profiles_with_missing_anchor",
                        after_cov,
                    )
                    unique_anchors_used = self._assert_non_bool_int(
                        after_cov.get("unique_anchors_used"),
                        "unique_anchors_used",
                        after_cov,
                    )
                    catalog_anchor_count = self._assert_non_bool_int(
                        after_cov.get("catalog_anchor_count"),
                        "catalog_anchor_count",
                        after_cov,
                    )
                    valid_coverage_pct = self._assert_non_bool_number(
                        after_cov.get("valid_coverage_pct"),
                        "valid_coverage_pct",
                        after_cov,
                    )

                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_cov}",
                    )
                    self.assertEqual(
                        valid_profiles,
                        2,
                        f"Expected profiles_with_valid_anchor == 2: {after_cov}",
                    )
                    self.assertEqual(
                        missing_profiles,
                        0,
                        f"Expected profiles_with_missing_anchor == 0: {after_cov}",
                    )
                    self.assertEqual(
                        valid_profiles + missing_profiles,
                        total_profiles,
                        f"Expected valid + missing == total_profiles: {after_cov}",
                    )
                    self.assertEqual(
                        unique_anchors_used,
                        1,
                        f"Expected unique_anchors_used == 1: {after_cov}",
                    )
                    self.assertGreaterEqual(
                        catalog_anchor_count,
                        174,
                        f"Expected catalog_anchor_count >= 174: {after_cov}",
                    )
                    self.assertEqual(
                        catalog_anchor_count,
                        empty_catalog_count,
                        f"Expected stable catalog_anchor_count: {after_cov}",
                    )
                    self.assertLess(
                        abs(valid_coverage_pct - 100.0),
                        0.05,
                        f"Expected valid_coverage_pct near 100.0: {after_cov}",
                    )

                    top_anchors = after_cov.get("top_anchors")
                    self.assertIsInstance(
                        top_anchors,
                        list,
                        f"top_anchors must be list: {after_cov}",
                    )
                    self.assertEqual(
                        len(top_anchors),
                        1,
                        f"Expected 1 entry in top_anchors: {after_cov}",
                    )

                    ordered_counts: list[int] = []
                    anchor_counts: dict[str, int] = {}
                    for entry in top_anchors:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"top_anchors element must be dict: {after_cov}",
                        )
                        anchor_id = entry.get("anchor_id")
                        self.assertIsInstance(
                            anchor_id,
                            str,
                            f"top_anchors[].anchor_id must be str: {entry}",
                        )
                        self.assertTrue(
                            anchor_id.strip(),
                            f"top_anchors[].anchor_id must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "top_anchors[].count",
                            after_cov,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"top_anchors[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "top_anchors[].percentage",
                            after_cov,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_profiles
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"top_anchors[].percentage mismatch: {entry}",
                        )
                        anchor_counts[anchor_id] = count
                        ordered_counts.append(count)

                    self.assertEqual(
                        anchor_counts,
                        {"real-windows11-rtx4070-us": 2},
                        f"Unexpected anchor counts in top_anchors: {after_cov}",
                    )
                    self.assertEqual(
                        ordered_counts,
                        sorted(ordered_counts, reverse=True),
                        f"Expected top_anchors sorted descending by count: {after_cov}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_audit_logs_actors(self) -> None:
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
                    # 1. Create profiles to generate audit log events
                    self._create_profile(
                        conn,
                        "Audit-Actor-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "Audit-Actor-2",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    # 2. Query GET /api/v1/audit-logs/actors
                    st, summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/actors",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/actors response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_events = self._assert_non_bool_int(
                        summary.get("total_events"),
                        "total_events",
                        summary,
                    )
                    self.assertGreaterEqual(
                        total_events,
                        2,
                        f"Expected total_events >= 2 after creating 2 profiles: {summary}",
                    )

                    unique_actors = self._assert_non_bool_int(
                        summary.get("unique_actors"),
                        "unique_actors",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_actors,
                        1,
                        f"Expected unique_actors >= 1: {summary}",
                    )

                    unique_actions = self._assert_non_bool_int(
                        summary.get("unique_actions"),
                        "unique_actions",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_actions,
                        1,
                        f"Expected unique_actions >= 1: {summary}",
                    )

                    by_actor = summary.get("by_actor")
                    self.assertIsInstance(
                        by_actor,
                        list,
                        f"by_actor must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_actor),
                        0,
                        f"Expected non-empty by_actor array: {summary}",
                    )
                    self.assertEqual(
                        len(by_actor),
                        unique_actors,
                        f"Expected len(by_actor) == unique_actors ({unique_actors}): {summary}",
                    )

                    actor_count_sum = 0
                    actor_counts_order: list[int] = []
                    for entry in by_actor:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_actor element must be dict: {summary}",
                        )
                        name = entry.get("name")
                        self.assertIsInstance(
                            name,
                            str,
                            f"by_actor[].name must be str: {entry}",
                        )
                        self.assertTrue(
                            name.strip(),
                            f"by_actor[].name must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_actor[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_actor[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_actor[].percentage",
                            summary,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_events
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_actor[].percentage mismatch: {entry}",
                        )
                        actor_count_sum += count
                        actor_counts_order.append(count)

                    self.assertEqual(
                        actor_count_sum,
                        total_events,
                        f"Expected sum(by_actor[].count) == total_events ({total_events}), got {actor_count_sum}: {summary}",
                    )
                    self.assertEqual(
                        actor_counts_order,
                        sorted(actor_counts_order, reverse=True),
                        f"Expected by_actor sorted descending by count: {summary}",
                    )

                    by_action = summary.get("by_action")
                    self.assertIsInstance(
                        by_action,
                        list,
                        f"by_action must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_action),
                        0,
                        f"Expected non-empty by_action array: {summary}",
                    )
                    self.assertEqual(
                        len(by_action),
                        unique_actions,
                        f"Expected len(by_action) == unique_actions ({unique_actions}): {summary}",
                    )

                    action_count_sum = 0
                    action_counts_order: list[int] = []
                    for entry in by_action:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_action element must be dict: {summary}",
                        )
                        name = entry.get("name")
                        self.assertIsInstance(
                            name,
                            str,
                            f"by_action[].name must be str: {entry}",
                        )
                        self.assertTrue(
                            name.strip(),
                            f"by_action[].name must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_action[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_action[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_action[].percentage",
                            summary,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_events
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_action[].percentage mismatch: {entry}",
                        )
                        action_count_sum += count
                        action_counts_order.append(count)

                    self.assertEqual(
                        action_count_sum,
                        total_events,
                        f"Expected sum(by_action[].count) == total_events ({total_events}), got {action_count_sum}: {summary}",
                    )
                    self.assertEqual(
                        action_counts_order,
                        sorted(action_counts_order, reverse=True),
                        f"Expected by_action sorted descending by count: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_anchor_coverage_and_audit_actors_endpoints(self) -> None:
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
                    "/api/v1/fleet/anchor-coverage",
                    "/api/v1/audit-logs/actors",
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
