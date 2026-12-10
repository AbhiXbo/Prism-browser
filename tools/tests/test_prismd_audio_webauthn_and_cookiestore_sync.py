# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Audio/WebAuthn Guard & CookieStore/Sync Isolation Tests."""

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


class TestPrismdAudioWebauthnAndCookieStoreSync(unittest.TestCase):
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

    def _assert_audio_webauthn_guard_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("biquad_coeff_deterministic"),
            True,
            f"Expected biquad_coeff_deterministic == True: {payload}",
        )
        self.assertIs(
            payload.get("compressor_reduction_clamped"),
            True,
            f"Expected compressor_reduction_clamped == True: {payload}",
        )
        self.assertIs(
            payload.get("webauthn_prf_isolated"),
            True,
            f"Expected webauthn_prf_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("media_session_coarsened"),
            True,
            f"Expected media_session_coarsened == True: {payload}",
        )

    def _assert_cookiestore_sync_isolation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("cookie_store_fpi_enforced"),
            True,
            f"Expected cookie_store_fpi_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("background_sync_isolated"),
            True,
            f"Expected background_sync_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("push_subscription_partitioned"),
            True,
            f"Expected push_subscription_partitioned == True: {payload}",
        )
        self.assertIs(
            payload.get("doh_bootstrap_isolated"),
            True,
            f"Expected doh_bootstrap_isolated == True: {payload}",
        )

    def test_01_audio_webauthn_guard(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/audio-webauthn-guard on an empty fleet
                        st_empty, empty_report, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/audio-webauthn-guard",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/audio-webauthn-guard response: {empty_report}",
                        )
                        self._assert_audio_webauthn_guard_invariants(empty_report)

                        empty_total = self._assert_non_bool_int(
                            empty_report.get("total_profiles"),
                            "total_profiles",
                            empty_report,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_report}",
                        )
                        empty_guarded = self._assert_non_bool_int(
                            empty_report.get("guarded_profiles"),
                            "guarded_profiles",
                            empty_report,
                        )
                        self.assertEqual(
                            empty_guarded,
                            0,
                            f"Expected guarded_profiles == 0 on empty fleet: {empty_report}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_report.get("guard_coverage_pct"),
                            "guard_coverage_pct",
                            empty_report,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected guard_coverage_pct >= 0.0: {empty_report}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected guard_coverage_pct <= 100.0: {empty_report}",
                        )

                        # 2. Create a profile and verify counts increment
                        self._create_profile(
                            conn,
                            "AudioWebAuthn-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_report, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/audio-webauthn-guard",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/audio-webauthn-guard response: {after_report}",
                        )
                        self._assert_audio_webauthn_guard_invariants(after_report)

                        after_total = self._assert_non_bool_int(
                            after_report.get("total_profiles"),
                            "total_profiles",
                            after_report,
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1} after creating profile: {after_report}",
                        )
                        after_guarded = self._assert_non_bool_int(
                            after_report.get("guarded_profiles"),
                            "guarded_profiles",
                            after_report,
                        )
                        self.assertEqual(
                            after_guarded,
                            empty_guarded + 1,
                            f"Expected guarded_profiles == {empty_guarded + 1} after creating profile: {after_report}",
                        )
                        self.assertLessEqual(
                            after_guarded,
                            after_total,
                            f"Expected guarded_profiles <= total_profiles: {after_report}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_report.get("guard_coverage_pct"),
                            "guard_coverage_pct",
                            after_report,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected guard_coverage_pct >= 0.0: {after_report}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected guard_coverage_pct <= 100.0: {after_report}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_cookiestore_sync_isolation(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/cookiestore-sync-isolation on an empty fleet
                        st_empty, empty_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/cookiestore-sync-isolation",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/cookiestore-sync-isolation response: {empty_status}",
                        )
                        self._assert_cookiestore_sync_isolation_invariants(empty_status)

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
                        empty_pct = self._assert_non_bool_number(
                            empty_status.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {empty_status}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {empty_status}",
                        )

                        # 2. Create a profile and verify CookieStore/Sync isolation counts update
                        self._create_profile(
                            conn,
                            "CookieStoreSync-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/cookiestore-sync-isolation",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/cookiestore-sync-isolation response: {after_status}",
                        )
                        self._assert_cookiestore_sync_isolation_invariants(after_status)

                        after_total = self._assert_non_bool_int(
                            after_status.get("total_profiles"),
                            "total_profiles",
                            after_status,
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1} after creating profile: {after_status}",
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
                        after_pct = self._assert_non_bool_number(
                            after_status.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            after_status,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {after_status}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {after_status}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_audio_webauthn_and_cookiestore_sync_endpoints(self) -> None:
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
                        "/api/v1/privacy/audio-webauthn-guard",
                        "/api/v1/privacy/cookiestore-sync-isolation",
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
