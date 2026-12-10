# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd RFP Isolation Status & Relay Pool Diagnostics Tests."""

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


class TestPrismdRfpAndRelayDiagnostics(unittest.TestCase):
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

    def _assert_rfp_isolation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("first_party_isolation_enforced"),
            True,
            f"Expected first_party_isolation_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("letterboxing_enabled"),
            True,
            f"Expected letterboxing_enabled == True: {payload}",
        )
        self.assertEqual(
            self._assert_non_bool_int(
                payload.get("letterbox_step_x"),
                "letterbox_step_x",
                payload,
            ),
            200,
            f"Expected letterbox_step_x == 200: {payload}",
        )
        self.assertEqual(
            self._assert_non_bool_int(
                payload.get("letterbox_step_y"),
                "letterbox_step_y",
                payload,
            ),
            100,
            f"Expected letterbox_step_y == 100: {payload}",
        )
        self.assertIs(
            payload.get("raf_timing_coarsened"),
            True,
            f"Expected raf_timing_coarsened == True: {payload}",
        )
        self.assertIs(
            payload.get("cross_os_font_isolation"),
            True,
            f"Expected cross_os_font_isolation == True: {payload}",
        )

    def _assert_relay_pool_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("loopback_only_bind"),
            True,
            f"Expected loopback_only_bind == True: {payload}",
        )
        self.assertIs(
            payload.get("dns_leak_guard_enforced"),
            True,
            f"Expected dns_leak_guard_enforced == True: {payload}",
        )

    def test_01_rfp_isolation_status(self) -> None:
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
                    # 1. Query GET /api/v1/privacy/rfp-isolation-status on an empty fleet
                    st_empty, empty_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/privacy/rfp-isolation-status",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/privacy/rfp-isolation-status response: {empty_status}",
                    )
                    self._assert_rfp_isolation_invariants(empty_status)

                    empty_total = self._assert_non_bool_int(
                        empty_status.get("total_profiles"),
                        "total_profiles",
                        empty_status,
                    )
                    self.assertEqual(
                        empty_total,
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_status}",
                    )
                    empty_isolated = self._assert_non_bool_int(
                        empty_status.get("isolated_profiles"),
                        "isolated_profiles",
                        empty_status,
                    )
                    self.assertEqual(
                        empty_isolated,
                        0,
                        f"Expected isolated_profiles == 0 on empty fleet: {empty_status}",
                    )
                    empty_cov = self._assert_non_bool_number(
                        empty_status.get("isolation_coverage_pct"),
                        "isolation_coverage_pct",
                        empty_status,
                    )
                    self.assertGreaterEqual(
                        empty_cov,
                        0.0,
                        f"Expected isolation_coverage_pct >= 0.0: {empty_status}",
                    )
                    self.assertLessEqual(
                        empty_cov,
                        100.0,
                        f"Expected isolation_coverage_pct <= 100.0: {empty_status}",
                    )

                    # 2. Create a profile and re-verify RFP isolation status
                    self._create_profile(
                        conn,
                        "RfpIsolation-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    st_after, after_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/privacy/rfp-isolation-status",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected populated GET /api/v1/privacy/rfp-isolation-status response: {after_status}",
                    )
                    self._assert_rfp_isolation_invariants(after_status)

                    after_total = self._assert_non_bool_int(
                        after_status.get("total_profiles"),
                        "total_profiles",
                        after_status,
                    )
                    self.assertEqual(
                        after_total,
                        1,
                        f"Expected total_profiles == 1 after creating profile: {after_status}",
                    )
                    after_isolated = self._assert_non_bool_int(
                        after_status.get("isolated_profiles"),
                        "isolated_profiles",
                        after_status,
                    )
                    self.assertGreaterEqual(
                        after_isolated,
                        0,
                        f"Expected isolated_profiles >= 0: {after_status}",
                    )
                    self.assertLessEqual(
                        after_isolated,
                        after_total,
                        f"Expected isolated_profiles <= total_profiles: {after_status}",
                    )
                    after_cov = self._assert_non_bool_number(
                        after_status.get("isolation_coverage_pct"),
                        "isolation_coverage_pct",
                        after_status,
                    )
                    expected_cov = (after_isolated * 100.0) / after_total
                    self.assertLess(
                        abs(after_cov - expected_cov),
                        0.1,
                        f"Expected isolation_coverage_pct ~= {expected_cov}: {after_status}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_relays_pool_diagnostics(self) -> None:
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
                    # 1. Query GET /api/v1/relays/pool-diagnostics on an empty fleet
                    st_empty, empty_diag, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/relays/pool-diagnostics",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/relays/pool-diagnostics response: {empty_diag}",
                    )
                    self._assert_relay_pool_invariants(empty_diag)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_diag.get("total_profiles"),
                            "total_profiles",
                            empty_diag,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_diag}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_diag.get("proxy_bound_profiles"),
                            "proxy_bound_profiles",
                            empty_diag,
                        ),
                        0,
                        f"Expected proxy_bound_profiles == 0 on empty fleet: {empty_diag}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_diag.get("direct_profiles"),
                            "direct_profiles",
                            empty_diag,
                        ),
                        0,
                        f"Expected direct_profiles == 0 on empty fleet: {empty_diag}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_diag.get("active_relays"),
                            "active_relays",
                            empty_diag,
                        ),
                        0,
                        f"Expected active_relays == 0 on empty fleet: {empty_diag}",
                    )
                    empty_cov = self._assert_non_bool_number(
                        empty_diag.get("proxy_coverage_pct"),
                        "proxy_coverage_pct",
                        empty_diag,
                    )
                    self.assertGreaterEqual(
                        empty_cov,
                        0.0,
                        f"Expected proxy_coverage_pct >= 0.0: {empty_diag}",
                    )
                    self.assertLessEqual(
                        empty_cov,
                        100.0,
                        f"Expected proxy_coverage_pct <= 100.0: {empty_diag}",
                    )

                    # 2. Create 2 profiles and start a relay on profile 1 only
                    pid1 = self._create_profile(
                        conn,
                        "RelayPool-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "RelayPool-Win11-2",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    st_start, relay_info, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/start",
                        {
                            "profile_id": pid1,
                            "upstream_scheme": "http",
                            "upstream_host": "127.0.0.1",
                            "upstream_port": 18080,
                            "username": "relay-user",
                            "password": "relay-secret",
                        },
                    )
                    self.assertEqual(
                        st_start,
                        201,
                        f"Relay start failed for '{pid1}': {relay_info}",
                    )

                    # 3. Re-query GET /api/v1/relays/pool-diagnostics
                    st_after, after_diag, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/relays/pool-diagnostics",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected populated GET /api/v1/relays/pool-diagnostics response: {after_diag}",
                    )
                    self._assert_relay_pool_invariants(after_diag)

                    total_profiles = self._assert_non_bool_int(
                        after_diag.get("total_profiles"),
                        "total_profiles",
                        after_diag,
                    )
                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_diag}",
                    )
                    proxy_bound = self._assert_non_bool_int(
                        after_diag.get("proxy_bound_profiles"),
                        "proxy_bound_profiles",
                        after_diag,
                    )
                    direct_profiles = self._assert_non_bool_int(
                        after_diag.get("direct_profiles"),
                        "direct_profiles",
                        after_diag,
                    )
                    self.assertGreaterEqual(
                        proxy_bound,
                        0,
                        f"Expected proxy_bound_profiles >= 0: {after_diag}",
                    )
                    self.assertGreaterEqual(
                        direct_profiles,
                        0,
                        f"Expected direct_profiles >= 0: {after_diag}",
                    )
                    self.assertEqual(
                        proxy_bound + direct_profiles,
                        total_profiles,
                        f"Expected proxy_bound_profiles + direct_profiles == total_profiles: {after_diag}",
                    )
                    active_relays = self._assert_non_bool_int(
                        after_diag.get("active_relays"),
                        "active_relays",
                        after_diag,
                    )
                    self.assertEqual(
                        active_relays,
                        1,
                        f"Expected active_relays == 1: {after_diag}",
                    )
                    after_cov = self._assert_non_bool_number(
                        after_diag.get("proxy_coverage_pct"),
                        "proxy_coverage_pct",
                        after_diag,
                    )
                    expected_cov = (proxy_bound * 100.0) / total_profiles
                    self.assertLess(
                        abs(after_cov - expected_cov),
                        0.1,
                        f"Expected proxy_coverage_pct ~= {expected_cov}: {after_diag}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_rfp_and_relay_diagnostics_endpoints(self) -> None:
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
                    "/api/v1/privacy/rfp-isolation-status",
                    "/api/v1/relays/pool-diagnostics",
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
