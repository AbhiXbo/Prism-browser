# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd WebCodecs/Peripheral Guard & FPI Network Summary Tests."""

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


def _stop_proc(proc: subprocess.Popen[str]) -> None:
    try:
        proc.terminate()
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=5)
    finally:
        if proc.stdout is not None:
            proc.stdout.close()
        if proc.stderr is not None:
            proc.stderr.close()


class TestPrismdWebcodecsAndFpiNetwork(unittest.TestCase):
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

    def _assert_webcodecs_peripheral_guard_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("webcodecs_concurrency_clamped"),
            True,
            f"Expected webcodecs_concurrency_clamped == True: {payload}",
        )
        max_decoders = self._assert_non_bool_int(
            payload.get("max_concurrent_decoders"),
            "max_concurrent_decoders",
            payload,
        )
        self.assertEqual(
            max_decoders,
            4,
            f"Expected max_concurrent_decoders == 4: {payload}",
        )
        self.assertIs(
            payload.get("peripheral_apis_blocked_by_default"),
            True,
            f"Expected peripheral_apis_blocked_by_default == True: {payload}",
        )
        self.assertIs(
            payload.get("bluetooth_discovery_suppressed"),
            True,
            f"Expected bluetooth_discovery_suppressed == True: {payload}",
        )

    def _assert_fpi_network_summary_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("dns_prefetch_isolated"),
            True,
            f"Expected dns_prefetch_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("http3_grease_coherent"),
            True,
            f"Expected http3_grease_coherent == True: {payload}",
        )
        self.assertIs(
            payload.get("csp_reporting_partitioned"),
            True,
            f"Expected csp_reporting_partitioned == True: {payload}",
        )
        self.assertIs(
            payload.get("ad_topics_suppressed"),
            True,
            f"Expected ad_topics_suppressed == True: {payload}",
        )
        self.assertIs(
            payload.get("storage_access_strict"),
            True,
            f"Expected storage_access_strict == True: {payload}",
        )

    def test_01_webcodecs_peripheral_guard(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            with subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            ) as proc:
                try:
                    _wait_ready(port)
                    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        # 1. Query GET /api/v1/privacy/webcodecs-peripheral-guard on an empty fleet
                        st_empty, empty_guard, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/webcodecs-peripheral-guard",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/webcodecs-peripheral-guard response: {empty_guard}",
                        )
                        self._assert_webcodecs_peripheral_guard_invariants(empty_guard)

                        empty_total = self._assert_non_bool_int(
                            empty_guard.get("total_profiles"),
                            "total_profiles",
                            empty_guard,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_guard}",
                        )
                        empty_guarded = self._assert_non_bool_int(
                            empty_guard.get("guarded_profiles"),
                            "guarded_profiles",
                            empty_guard,
                        )
                        self.assertEqual(
                            empty_guarded,
                            0,
                            f"Expected guarded_profiles == 0 on empty fleet: {empty_guard}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_guard.get("guard_coverage_pct"),
                            "guard_coverage_pct",
                            empty_guard,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected guard_coverage_pct >= 0.0: {empty_guard}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected guard_coverage_pct <= 100.0: {empty_guard}",
                        )

                        # 2. Create a profile and re-verify WebCodecs/peripheral guard summary
                        self._create_profile(
                            conn,
                            "WebCodecsGuard-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_guard, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/webcodecs-peripheral-guard",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/webcodecs-peripheral-guard response: {after_guard}",
                        )
                        self._assert_webcodecs_peripheral_guard_invariants(after_guard)

                        after_total = self._assert_non_bool_int(
                            after_guard.get("total_profiles"),
                            "total_profiles",
                            after_guard,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_guard}",
                        )
                        after_guarded = self._assert_non_bool_int(
                            after_guard.get("guarded_profiles"),
                            "guarded_profiles",
                            after_guard,
                        )
                        self.assertGreaterEqual(
                            after_guarded,
                            0,
                            f"Expected guarded_profiles >= 0: {after_guard}",
                        )
                        self.assertLessEqual(
                            after_guarded,
                            after_total,
                            f"Expected guarded_profiles <= total_profiles: {after_guard}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_guard.get("guard_coverage_pct"),
                            "guard_coverage_pct",
                            after_guard,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected guard_coverage_pct >= 0.0: {after_guard}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected guard_coverage_pct <= 100.0: {after_guard}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_fpi_network_summary(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            with subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            ) as proc:
                try:
                    _wait_ready(port)
                    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        # 1. Query GET /api/v1/privacy/fpi-network-summary on an empty fleet
                        st_empty, empty_summary, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/fpi-network-summary",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/fpi-network-summary response: {empty_summary}",
                        )
                        self._assert_fpi_network_summary_invariants(empty_summary)

                        empty_total = self._assert_non_bool_int(
                            empty_summary.get("total_profiles"),
                            "total_profiles",
                            empty_summary,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_summary}",
                        )
                        empty_relays = self._assert_non_bool_int(
                            empty_summary.get("active_relays"),
                            "active_relays",
                            empty_summary,
                        )
                        self.assertGreaterEqual(
                            empty_relays,
                            0,
                            f"Expected active_relays >= 0 on empty fleet: {empty_summary}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_summary.get("fpi_compliance_pct"),
                            "fpi_compliance_pct",
                            empty_summary,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected fpi_compliance_pct >= 0.0: {empty_summary}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected fpi_compliance_pct <= 100.0: {empty_summary}",
                        )

                        # 2. Create a profile and re-verify FPI network summary
                        self._create_profile(
                            conn,
                            "FpiNetwork-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_summary, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/fpi-network-summary",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/fpi-network-summary response: {after_summary}",
                        )
                        self._assert_fpi_network_summary_invariants(after_summary)

                        after_total = self._assert_non_bool_int(
                            after_summary.get("total_profiles"),
                            "total_profiles",
                            after_summary,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_summary}",
                        )
                        after_relays = self._assert_non_bool_int(
                            after_summary.get("active_relays"),
                            "active_relays",
                            after_summary,
                        )
                        self.assertGreaterEqual(
                            after_relays,
                            0,
                            f"Expected active_relays >= 0: {after_summary}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_summary.get("fpi_compliance_pct"),
                            "fpi_compliance_pct",
                            after_summary,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected fpi_compliance_pct >= 0.0: {after_summary}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected fpi_compliance_pct <= 100.0: {after_summary}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_webcodecs_and_fpi_network_endpoints(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            with subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            ) as proc:
                try:
                    _wait_ready(port)

                    endpoints = (
                        "/api/v1/privacy/webcodecs-peripheral-guard",
                        "/api/v1/privacy/fpi-network-summary",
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
                    _stop_proc(proc)


if __name__ == "__main__":
    unittest.main(verbosity=2)
