# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Timing Precision Audit & Relay Circuit Isolation Tests."""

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


class TestPrismdTimingAndCircuitIsolation(unittest.TestCase):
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

    def _assert_timing_precision_audit_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("timer_coarsening_enabled"),
            True,
            f"Expected timer_coarsening_enabled == True: {payload}",
        )
        resolution_us = self._assert_non_bool_int(
            payload.get("performance_now_resolution_us"),
            "performance_now_resolution_us",
            payload,
        )
        self.assertEqual(
            resolution_us,
            100,
            f"Expected performance_now_resolution_us == 100: {payload}",
        )
        self.assertIs(
            payload.get("shared_array_buffer_isolated"),
            True,
            f"Expected shared_array_buffer_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("deterministic_jitter_per_profile"),
            True,
            f"Expected deterministic_jitter_per_profile == True: {payload}",
        )

    def _assert_relay_circuit_isolation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("per_profile_circuit_isolation"),
            True,
            f"Expected per_profile_circuit_isolation == True: {payload}",
        )
        self.assertIs(
            payload.get("credential_redaction_enforced"),
            True,
            f"Expected credential_redaction_enforced == True: {payload}",
        )

    def test_01_timing_precision_audit(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/timing-precision-audit on an empty fleet
                        st_empty, empty_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/timing-precision-audit",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/timing-precision-audit response: {empty_audit}",
                        )
                        self._assert_timing_precision_audit_invariants(empty_audit)

                        empty_total = self._assert_non_bool_int(
                            empty_audit.get("total_profiles"),
                            "total_profiles",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_audit}",
                        )
                        empty_audited = self._assert_non_bool_int(
                            empty_audit.get("audited_profiles"),
                            "audited_profiles",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_audited,
                            0,
                            f"Expected audited_profiles == 0 on empty fleet: {empty_audit}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_audit.get("coverage_pct"),
                            "coverage_pct",
                            empty_audit,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected coverage_pct >= 0.0: {empty_audit}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected coverage_pct <= 100.0: {empty_audit}",
                        )

                        # 2. Create a profile and verify total_profiles increments
                        self._create_profile(
                            conn,
                            "TimingAudit-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/timing-precision-audit",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/timing-precision-audit response: {after_audit}",
                        )
                        self._assert_timing_precision_audit_invariants(after_audit)

                        after_total = self._assert_non_bool_int(
                            after_audit.get("total_profiles"),
                            "total_profiles",
                            after_audit,
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1} after creating profile: {after_audit}",
                        )
                        after_audited = self._assert_non_bool_int(
                            after_audit.get("audited_profiles"),
                            "audited_profiles",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_audited,
                            0,
                            f"Expected audited_profiles >= 0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_audited,
                            after_total,
                            f"Expected audited_profiles <= total_profiles: {after_audit}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_audit.get("coverage_pct"),
                            "coverage_pct",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected coverage_pct >= 0.0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected coverage_pct <= 100.0: {after_audit}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_relay_circuit_isolation(self) -> None:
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
                        # 1. Query GET /api/v1/relays/circuit-isolation on an empty fleet
                        st_empty, empty_iso, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/relays/circuit-isolation",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/relays/circuit-isolation response: {empty_iso}",
                        )
                        self._assert_relay_circuit_isolation_invariants(empty_iso)

                        empty_total = self._assert_non_bool_int(
                            empty_iso.get("total_profiles"),
                            "total_profiles",
                            empty_iso,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_iso}",
                        )
                        empty_relay_backed = self._assert_non_bool_int(
                            empty_iso.get("relay_backed_profiles"),
                            "relay_backed_profiles",
                            empty_iso,
                        )
                        self.assertEqual(
                            empty_relay_backed,
                            0,
                            f"Expected relay_backed_profiles == 0 on empty fleet: {empty_iso}",
                        )
                        empty_direct = self._assert_non_bool_int(
                            empty_iso.get("direct_profiles"),
                            "direct_profiles",
                            empty_iso,
                        )
                        self.assertEqual(
                            empty_direct,
                            0,
                            f"Expected direct_profiles == 0 on empty fleet: {empty_iso}",
                        )
                        empty_circuits = self._assert_non_bool_int(
                            empty_iso.get("isolated_circuits"),
                            "isolated_circuits",
                            empty_iso,
                        )
                        self.assertEqual(
                            empty_circuits,
                            0,
                            f"Expected isolated_circuits == 0 on empty fleet: {empty_iso}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_iso.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            empty_iso,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {empty_iso}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {empty_iso}",
                        )

                        # 2. Create 2 profiles and start a credentialed relay on profile 1 only
                        pid1 = self._create_profile(
                            conn,
                            "CircuitIso-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )
                        self._create_profile(
                            conn,
                            "CircuitIso-Win11-2",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        relay_user = "circuit-iso-user"
                        relay_pass = "circuit-iso-secret-token"
                        st_start, relay_info, _ = _request_json(
                            conn,
                            "POST",
                            "/api/v1/proxies/start",
                            {
                                "profile_id": pid1,
                                "upstream_scheme": "http",
                                "upstream_host": "127.0.0.1",
                                "upstream_port": 18080,
                                "username": relay_user,
                                "password": relay_pass,
                            },
                        )
                        self.assertEqual(
                            st_start,
                            201,
                            f"Relay start failed for '{pid1}': {relay_info}",
                        )

                        # 3. Re-query GET /api/v1/relays/circuit-isolation and verify counts & redaction
                        st_after, after_iso, raw_after = _request_json(
                            conn,
                            "GET",
                            "/api/v1/relays/circuit-isolation",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/relays/circuit-isolation response: {after_iso}",
                        )
                        self._assert_relay_circuit_isolation_invariants(after_iso)

                        after_total = self._assert_non_bool_int(
                            after_iso.get("total_profiles"),
                            "total_profiles",
                            after_iso,
                        )
                        self.assertEqual(
                            after_total,
                            2,
                            f"Expected total_profiles == 2 after creating profiles: {after_iso}",
                        )
                        after_relay_backed = self._assert_non_bool_int(
                            after_iso.get("relay_backed_profiles"),
                            "relay_backed_profiles",
                            after_iso,
                        )
                        after_direct = self._assert_non_bool_int(
                            after_iso.get("direct_profiles"),
                            "direct_profiles",
                            after_iso,
                        )
                        self.assertGreaterEqual(
                            after_relay_backed,
                            0,
                            f"Expected relay_backed_profiles >= 0: {after_iso}",
                        )
                        self.assertGreaterEqual(
                            after_direct,
                            0,
                            f"Expected direct_profiles >= 0: {after_iso}",
                        )
                        self.assertEqual(
                            after_relay_backed + after_direct,
                            after_total,
                            f"Expected relay_backed_profiles + direct_profiles == total_profiles: {after_iso}",
                        )
                        after_circuits = self._assert_non_bool_int(
                            after_iso.get("isolated_circuits"),
                            "isolated_circuits",
                            after_iso,
                        )
                        self.assertGreaterEqual(
                            after_circuits,
                            1,
                            f"Expected isolated_circuits >= 1 after starting relay: {after_iso}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_iso.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            after_iso,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {after_iso}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {after_iso}",
                        )

                        # Verify credentials are never leaked in the response payload
                        self.assertNotIn(
                            relay_user,
                            raw_after,
                            f"Relay username leaked in circuit-isolation response: {raw_after}",
                        )
                        self.assertNotIn(
                            relay_pass,
                            raw_after,
                            f"Relay password leaked in circuit-isolation response: {raw_after}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_timing_and_circuit_isolation_endpoints(self) -> None:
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
                        "/api/v1/privacy/timing-precision-audit",
                        "/api/v1/relays/circuit-isolation",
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
