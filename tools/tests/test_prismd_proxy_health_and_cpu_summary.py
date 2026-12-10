# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Proxy Health & Anchor CPU Summary Tests."""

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


class TestPrismdProxyHealthAndCpuSummary(unittest.TestCase):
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

    def _start_relay(
        self,
        conn: http.client.HTTPConnection,
        profile_id: str,
        upstream_scheme: str = "http",
        upstream_port: int = 18080,
    ) -> dict:
        status, relay_info, _ = _request_json(
            conn,
            "POST",
            "/api/v1/proxies/start",
            {
                "profile_id": profile_id,
                "upstream_scheme": upstream_scheme,
                "upstream_host": "127.0.0.1",
                "upstream_port": upstream_port,
            },
        )
        self.assertEqual(
            status,
            201,
            f"Proxy relay start ({upstream_scheme}) failed for '{profile_id}': {relay_info}",
        )
        self.assertEqual(
            relay_info.get("profile_id"),
            profile_id,
            f"Unexpected profile_id in relay response: {relay_info}",
        )
        return relay_info

    def test_01_fleet_proxy_health(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/proxy-health on an empty fleet
                    st_empty, empty_health, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/proxy-health",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/proxy-health response: {empty_health}",
                    )
                    self.assertIsInstance(empty_health, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_health.get("total_profiles"),
                            "total_profiles",
                            empty_health,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_health}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_health.get("profiles_with_proxy"),
                            "profiles_with_proxy",
                            empty_health,
                        ),
                        0,
                        f"Expected profiles_with_proxy == 0 on empty fleet: {empty_health}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_health.get("profiles_with_active_relay"),
                            "profiles_with_active_relay",
                            empty_health,
                        ),
                        0,
                        f"Expected profiles_with_active_relay == 0 on empty fleet: {empty_health}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_health.get("profiles_with_inactive_relay"),
                            "profiles_with_inactive_relay",
                            empty_health,
                        ),
                        0,
                        f"Expected profiles_with_inactive_relay == 0 on empty fleet: {empty_health}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_health.get("direct_profiles"),
                            "direct_profiles",
                            empty_health,
                        ),
                        0,
                        f"Expected direct_profiles == 0 on empty fleet: {empty_health}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_health.get("active_relay_coverage_pct"),
                        "active_relay_coverage_pct",
                        empty_health,
                    )
                    self.assertLess(
                        abs(empty_pct - 0.0),
                        0.01,
                        f"Expected active_relay_coverage_pct == 0.0 on empty fleet: {empty_health}",
                    )
                    empty_profiles = empty_health.get("profiles")
                    self.assertIsInstance(
                        empty_profiles,
                        list,
                        f"profiles must be list: {empty_health}",
                    )
                    self.assertEqual(
                        len(empty_profiles),
                        0,
                        f"Expected empty profiles list on empty fleet: {empty_health}",
                    )

                    # 2. Populate fleet with 1 direct profile and 1 proxied profile
                    pid_direct = self._create_profile(
                        conn,
                        "ProxyHealth-Direct-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    pid_proxied = self._create_profile(
                        conn,
                        "ProxyHealth-Proxied-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._start_relay(
                        conn,
                        pid_proxied,
                        upstream_scheme="http",
                        upstream_port=18080,
                    )

                    # 3. Query GET /api/v1/fleet/proxy-health on populated fleet
                    st_after, after_health, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/proxy-health",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/proxy-health response: {after_health}",
                    )
                    self.assertIsInstance(after_health, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_health.get("total_profiles"),
                        "total_profiles",
                        after_health,
                    )
                    profiles_with_proxy = self._assert_non_bool_int(
                        after_health.get("profiles_with_proxy"),
                        "profiles_with_proxy",
                        after_health,
                    )
                    profiles_with_active_relay = self._assert_non_bool_int(
                        after_health.get("profiles_with_active_relay"),
                        "profiles_with_active_relay",
                        after_health,
                    )
                    profiles_with_inactive_relay = self._assert_non_bool_int(
                        after_health.get("profiles_with_inactive_relay"),
                        "profiles_with_inactive_relay",
                        after_health,
                    )
                    direct_profiles = self._assert_non_bool_int(
                        after_health.get("direct_profiles"),
                        "direct_profiles",
                        after_health,
                    )
                    active_relay_coverage_pct = self._assert_non_bool_number(
                        after_health.get("active_relay_coverage_pct"),
                        "active_relay_coverage_pct",
                        after_health,
                    )

                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_health}",
                    )
                    self.assertEqual(
                        profiles_with_proxy,
                        1,
                        f"Expected profiles_with_proxy == 1: {after_health}",
                    )
                    self.assertEqual(
                        profiles_with_active_relay,
                        1,
                        f"Expected profiles_with_active_relay == 1: {after_health}",
                    )
                    self.assertEqual(
                        profiles_with_inactive_relay,
                        0,
                        f"Expected profiles_with_inactive_relay == 0: {after_health}",
                    )
                    self.assertEqual(
                        direct_profiles,
                        1,
                        f"Expected direct_profiles == 1: {after_health}",
                    )
                    self.assertEqual(
                        profiles_with_active_relay + profiles_with_inactive_relay,
                        profiles_with_proxy,
                        f"Expected active + inactive == profiles_with_proxy: {after_health}",
                    )
                    self.assertEqual(
                        profiles_with_proxy + direct_profiles,
                        total_profiles,
                        f"Expected proxied + direct == total_profiles: {after_health}",
                    )
                    self.assertLess(
                        abs(active_relay_coverage_pct - 50.0),
                        0.05,
                        f"Expected active_relay_coverage_pct near 50.0: {after_health}",
                    )

                    profiles_list = after_health.get("profiles")
                    self.assertIsInstance(
                        profiles_list,
                        list,
                        f"profiles must be list: {after_health}",
                    )
                    self.assertEqual(
                        len(profiles_list),
                        2,
                        f"Expected 2 entries in profiles: {after_health}",
                    )

                    by_id: dict[str, dict] = {}
                    ordered_ids: list[str] = []
                    for entry in profiles_list:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"profiles element must be dict: {after_health}",
                        )
                        profile_id = entry.get("profile_id")
                        self.assertIsInstance(
                            profile_id,
                            str,
                            f"profiles[].profile_id must be str: {entry}",
                        )
                        self.assertTrue(
                            profile_id.strip(),
                            f"profiles[].profile_id must be non-empty: {entry}",
                        )
                        name = entry.get("name")
                        self.assertIsInstance(
                            name,
                            str,
                            f"profiles[].name must be str: {entry}",
                        )
                        self.assertTrue(
                            name.strip(),
                            f"profiles[].name must be non-empty: {entry}",
                        )
                        self.assertIsInstance(
                            entry.get("has_proxy"),
                            bool,
                            f"profiles[].has_proxy must be bool: {entry}",
                        )
                        self.assertIsInstance(
                            entry.get("relay_active"),
                            bool,
                            f"profiles[].relay_active must be bool: {entry}",
                        )
                        status = entry.get("status")
                        self.assertIsInstance(
                            status,
                            str,
                            f"profiles[].status must be str: {entry}",
                        )
                        self.assertIn(
                            status,
                            ("direct", "active", "inactive"),
                            f"Unexpected profiles[].status value: {entry}",
                        )
                        by_id[profile_id] = entry
                        ordered_ids.append(profile_id)

                    self.assertEqual(
                        ordered_ids,
                        sorted(ordered_ids),
                        f"Expected profiles sorted ascending by profile_id: {after_health}",
                    )
                    self.assertIn(pid_direct, by_id, f"Missing direct profile: {after_health}")
                    self.assertIn(pid_proxied, by_id, f"Missing proxied profile: {after_health}")

                    direct_entry = by_id[pid_direct]
                    self.assertEqual(direct_entry.get("name"), "ProxyHealth-Direct-1")
                    self.assertIs(direct_entry.get("has_proxy"), False)
                    self.assertIs(direct_entry.get("relay_active"), False)
                    self.assertEqual(direct_entry.get("status"), "direct")

                    proxied_entry = by_id[pid_proxied]
                    self.assertEqual(proxied_entry.get("name"), "ProxyHealth-Proxied-1")
                    self.assertIs(proxied_entry.get("has_proxy"), True)
                    self.assertIs(proxied_entry.get("relay_active"), True)
                    self.assertEqual(proxied_entry.get("status"), "active")
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_cpu_summary(self) -> None:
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
                    st, summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/cpu-summary",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/anchors/cpu-summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_anchors = self._assert_non_bool_int(
                        summary.get("total_anchors"),
                        "total_anchors",
                        summary,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        178,
                        f"Expected total_anchors >= 178: {summary}",
                    )

                    unique_core_counts = self._assert_non_bool_int(
                        summary.get("unique_core_counts"),
                        "unique_core_counts",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_core_counts,
                        1,
                        f"Expected unique_core_counts >= 1: {summary}",
                    )

                    unique_memory_gb = self._assert_non_bool_int(
                        summary.get("unique_memory_gb"),
                        "unique_memory_gb",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_memory_gb,
                        1,
                        f"Expected unique_memory_gb >= 1: {summary}",
                    )

                    by_cores = summary.get("by_cores")
                    self.assertIsInstance(
                        by_cores,
                        list,
                        f"by_cores must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_cores),
                        0,
                        f"Expected non-empty by_cores array: {summary}",
                    )
                    self.assertEqual(
                        len(by_cores),
                        unique_core_counts,
                        f"Expected len(by_cores) == unique_core_counts ({unique_core_counts}): {summary}",
                    )

                    cores_count_sum = 0
                    cores_counts_order: list[int] = []
                    for entry in by_cores:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_cores element must be dict: {summary}",
                        )
                        label = entry.get("label")
                        self.assertIsInstance(
                            label,
                            str,
                            f"by_cores[].label must be str: {entry}",
                        )
                        self.assertTrue(
                            label.strip(),
                            f"by_cores[].label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_cores[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_cores[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_cores[].percentage",
                            summary,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_anchors
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_cores[].percentage mismatch: {entry}",
                        )
                        cores_count_sum += count
                        cores_counts_order.append(count)

                    self.assertEqual(
                        cores_count_sum,
                        total_anchors,
                        f"Expected sum(by_cores[].count) == total_anchors ({total_anchors}), got {cores_count_sum}: {summary}",
                    )
                    self.assertEqual(
                        cores_counts_order,
                        sorted(cores_counts_order, reverse=True),
                        f"Expected by_cores sorted descending by count: {summary}",
                    )

                    by_memory_gb = summary.get("by_memory_gb")
                    self.assertIsInstance(
                        by_memory_gb,
                        list,
                        f"by_memory_gb must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_memory_gb),
                        0,
                        f"Expected non-empty by_memory_gb array: {summary}",
                    )
                    self.assertEqual(
                        len(by_memory_gb),
                        unique_memory_gb,
                        f"Expected len(by_memory_gb) == unique_memory_gb ({unique_memory_gb}): {summary}",
                    )

                    memory_count_sum = 0
                    memory_counts_order: list[int] = []
                    for entry in by_memory_gb:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_memory_gb element must be dict: {summary}",
                        )
                        label = entry.get("label")
                        self.assertIsInstance(
                            label,
                            str,
                            f"by_memory_gb[].label must be str: {entry}",
                        )
                        self.assertTrue(
                            label.strip(),
                            f"by_memory_gb[].label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_memory_gb[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_memory_gb[].count must be >= 1: {entry}",
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_memory_gb[].percentage",
                            summary,
                        )
                        self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                        self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        expected_pct = (count * 100.0) / total_anchors
                        self.assertLessEqual(
                            abs(pct - expected_pct),
                            0.15,
                            f"by_memory_gb[].percentage mismatch: {entry}",
                        )
                        memory_count_sum += count
                        memory_counts_order.append(count)

                    self.assertEqual(
                        memory_count_sum,
                        total_anchors,
                        f"Expected sum(by_memory_gb[].count) == total_anchors ({total_anchors}), got {memory_count_sum}: {summary}",
                    )
                    self.assertEqual(
                        memory_counts_order,
                        sorted(memory_counts_order, reverse=True),
                        f"Expected by_memory_gb sorted descending by count: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_proxy_health_and_cpu_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/proxy-health",
                    "/api/v1/anchors/cpu-summary",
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
