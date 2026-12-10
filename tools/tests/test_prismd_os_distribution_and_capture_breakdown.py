# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet OS Distribution & Built-in Capture OS Breakdown Tests."""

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


class TestPrismdOsDistributionAndCaptureBreakdown(unittest.TestCase):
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

    def test_01_fleet_os_distribution(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/os-distribution on an empty fleet
                    st_empty, empty_dist, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/os-distribution",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/os-distribution response: {empty_dist}",
                    )
                    self.assertIsInstance(empty_dist, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("total_profiles"),
                            "total_profiles",
                            empty_dist,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("resolved_profiles"),
                            "resolved_profiles",
                            empty_dist,
                        ),
                        0,
                        f"Expected resolved_profiles == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("unresolved_profiles"),
                            "unresolved_profiles",
                            empty_dist,
                        ),
                        0,
                        f"Expected unresolved_profiles == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("unique_os_families"),
                            "unique_os_families",
                            empty_dist,
                        ),
                        0,
                        f"Expected unique_os_families == 0 on empty fleet: {empty_dist}",
                    )
                    empty_dominant = empty_dist.get("dominant_os")
                    self.assertIsInstance(
                        empty_dominant,
                        str,
                        f"dominant_os must be str on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        empty_dominant,
                        "none",
                        f"Expected dominant_os == 'none' on empty fleet: {empty_dist}",
                    )
                    empty_by_os = empty_dist.get("by_os")
                    self.assertIsInstance(
                        empty_by_os,
                        list,
                        f"by_os must be list: {empty_dist}",
                    )
                    self.assertEqual(
                        len(empty_by_os),
                        0,
                        f"Expected empty by_os list on empty fleet: {empty_dist}",
                    )

                    # 2. Populate fleet with profiles using real-windows11-rtx4070-us
                    self._create_profile(
                        conn,
                        "OsDist-Win11-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "OsDist-Win11-2",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    # 3. Query GET /api/v1/fleet/os-distribution on populated fleet
                    st_after, after_dist, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/os-distribution",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/os-distribution response: {after_dist}",
                    )
                    self.assertIsInstance(after_dist, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_dist.get("total_profiles"),
                        "total_profiles",
                        after_dist,
                    )
                    resolved_profiles = self._assert_non_bool_int(
                        after_dist.get("resolved_profiles"),
                        "resolved_profiles",
                        after_dist,
                    )
                    unresolved_profiles = self._assert_non_bool_int(
                        after_dist.get("unresolved_profiles"),
                        "unresolved_profiles",
                        after_dist,
                    )
                    unique_os_families = self._assert_non_bool_int(
                        after_dist.get("unique_os_families"),
                        "unique_os_families",
                        after_dist,
                    )

                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_dist}",
                    )
                    self.assertEqual(
                        resolved_profiles,
                        2,
                        f"Expected resolved_profiles == 2: {after_dist}",
                    )
                    self.assertEqual(
                        unresolved_profiles,
                        0,
                        f"Expected unresolved_profiles == 0: {after_dist}",
                    )
                    self.assertEqual(
                        resolved_profiles + unresolved_profiles,
                        total_profiles,
                        f"Expected resolved + unresolved == total_profiles: {after_dist}",
                    )
                    self.assertEqual(
                        unique_os_families,
                        1,
                        f"Expected unique_os_families == 1: {after_dist}",
                    )

                    dominant_os = after_dist.get("dominant_os")
                    self.assertIsInstance(
                        dominant_os,
                        str,
                        f"dominant_os must be str: {after_dist}",
                    )
                    self.assertTrue(
                        dominant_os.strip(),
                        f"dominant_os must be non-empty: {after_dist}",
                    )
                    self.assertNotEqual(
                        dominant_os,
                        "none",
                        f"Expected dominant_os != 'none' on populated fleet: {after_dist}",
                    )
                    self.assertIn(
                        "win",
                        dominant_os.lower(),
                        f"Expected Windows dominant_os for real-windows11-rtx4070-us: {after_dist}",
                    )

                    by_os = after_dist.get("by_os")
                    self.assertIsInstance(
                        by_os,
                        list,
                        f"by_os must be list: {after_dist}",
                    )
                    self.assertEqual(
                        len(by_os),
                        unique_os_families,
                        f"Expected len(by_os) == unique_os_families ({unique_os_families}): {after_dist}",
                    )

                    count_sum = 0
                    counts_order: list[int] = []
                    seen_families: set[str] = set()
                    for entry in by_os:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_os element must be dict: {after_dist}",
                        )
                        os_family = entry.get("os_family")
                        self.assertIsInstance(
                            os_family,
                            str,
                            f"by_os[].os_family must be str: {entry}",
                        )
                        self.assertTrue(
                            os_family.strip(),
                            f"by_os[].os_family must be non-empty: {entry}",
                        )
                        self.assertNotIn(
                            os_family,
                            seen_families,
                            f"Duplicate os_family in by_os: {after_dist}",
                        )
                        seen_families.add(os_family)

                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_os[].count",
                            after_dist,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_os[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_os[].percentage",
                            after_dist,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_profiles
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_os[].percentage mismatch: {entry}",
                        )
                        count_sum += count
                        counts_order.append(count)

                    self.assertEqual(
                        count_sum,
                        resolved_profiles,
                        f"Expected sum(by_os[].count) == resolved_profiles ({resolved_profiles}), got {count_sum}: {after_dist}",
                    )
                    self.assertEqual(
                        counts_order,
                        sorted(counts_order, reverse=True),
                        f"Expected by_os sorted descending by count: {after_dist}",
                    )
                    self.assertEqual(
                        by_os[0].get("os_family"),
                        dominant_os,
                        f"Expected by_os[0].os_family == dominant_os: {after_dist}",
                    )
                    self.assertEqual(
                        by_os[0].get("count"),
                        2,
                        f"Expected by_os[0].count == 2: {after_dist}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_captures_os_breakdown(self) -> None:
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
                    st, breakdown, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/captures/os-breakdown",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/captures/os-breakdown response: {breakdown}",
                    )
                    self.assertIsInstance(breakdown, dict)

                    total_builtin_captures = self._assert_non_bool_int(
                        breakdown.get("total_builtin_captures"),
                        "total_builtin_captures",
                        breakdown,
                    )
                    self.assertGreaterEqual(
                        total_builtin_captures,
                        182,
                        f"Expected total_builtin_captures >= 182: {breakdown}",
                    )

                    unique_os_families = self._assert_non_bool_int(
                        breakdown.get("unique_os_families"),
                        "unique_os_families",
                        breakdown,
                    )
                    self.assertGreaterEqual(
                        unique_os_families,
                        4,
                        f"Expected unique_os_families >= 4: {breakdown}",
                    )

                    by_os = breakdown.get("by_os")
                    self.assertIsInstance(
                        by_os,
                        list,
                        f"by_os must be list: {breakdown}",
                    )
                    self.assertGreater(
                        len(by_os),
                        0,
                        f"Expected non-empty by_os array: {breakdown}",
                    )
                    self.assertEqual(
                        len(by_os),
                        unique_os_families,
                        f"Expected len(by_os) == unique_os_families ({unique_os_families}): {breakdown}",
                    )

                    count_sum = 0
                    counts_order: list[int] = []
                    seen_families: set[str] = set()
                    for entry in by_os:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_os element must be dict: {breakdown}",
                        )
                        os_family = entry.get("os_family")
                        self.assertIsInstance(
                            os_family,
                            str,
                            f"by_os[].os_family must be str: {entry}",
                        )
                        self.assertTrue(
                            os_family.strip(),
                            f"by_os[].os_family must be non-empty: {entry}",
                        )
                        self.assertNotIn(
                            os_family,
                            seen_families,
                            f"Duplicate os_family in by_os: {breakdown}",
                        )
                        seen_families.add(os_family)

                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_os[].count",
                            breakdown,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_os[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_os[].percentage",
                            breakdown,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_builtin_captures
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_os[].percentage mismatch: {entry}",
                        )
                        count_sum += count
                        counts_order.append(count)

                    self.assertEqual(
                        count_sum,
                        total_builtin_captures,
                        f"Expected sum(by_os[].count) == total_builtin_captures ({total_builtin_captures}), got {count_sum}: {breakdown}",
                    )
                    self.assertEqual(
                        counts_order,
                        sorted(counts_order, reverse=True),
                        f"Expected by_os sorted descending by count: {breakdown}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_os_distribution_and_capture_breakdown_endpoints(self) -> None:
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
                    "/api/v1/fleet/os-distribution",
                    "/api/v1/captures/os-breakdown",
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
