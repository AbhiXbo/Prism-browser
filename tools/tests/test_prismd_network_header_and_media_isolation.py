# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Network Header Coherence & Media Surface Isolation Tests."""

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


class TestPrismdNetworkHeaderAndMediaIsolation(unittest.TestCase):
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

    def _assert_network_header_coherence_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("accept_language_rfp_normalized"),
            True,
            f"Expected accept_language_rfp_normalized == True: {payload}",
        )
        self.assertIs(
            payload.get("referer_strict_trimmed"),
            True,
            f"Expected referer_strict_trimmed == True: {payload}",
        )
        self.assertIs(
            payload.get("client_hints_os_coherent"),
            True,
            f"Expected client_hints_os_coherent == True: {payload}",
        )
        self.assertIs(
            payload.get("websocket_sse_fpi_isolated"),
            True,
            f"Expected websocket_sse_fpi_isolated == True: {payload}",
        )

    def _assert_media_surface_isolation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("audio_sinkid_isolated"),
            True,
            f"Expected audio_sinkid_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("battery_vibration_suppressed"),
            True,
            f"Expected battery_vibration_suppressed == True: {payload}",
        )
        self.assertIs(
            payload.get("wake_lock_eyedropper_guarded"),
            True,
            f"Expected wake_lock_eyedropper_guarded == True: {payload}",
        )
        self.assertIs(
            payload.get("webrtc_rtp_order_anchored"),
            True,
            f"Expected webrtc_rtp_order_anchored == True: {payload}",
        )

    def test_01_network_header_coherence(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/network-header-coherence on an empty fleet
                        st_empty, empty_coherence, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/network-header-coherence",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/network-header-coherence response: {empty_coherence}",
                        )
                        self._assert_network_header_coherence_invariants(empty_coherence)

                        empty_total = self._assert_non_bool_int(
                            empty_coherence.get("total_profiles"),
                            "total_profiles",
                            empty_coherence,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_coherence}",
                        )
                        empty_coherent = self._assert_non_bool_int(
                            empty_coherence.get("coherent_profiles"),
                            "coherent_profiles",
                            empty_coherence,
                        )
                        self.assertEqual(
                            empty_coherent,
                            0,
                            f"Expected coherent_profiles == 0 on empty fleet: {empty_coherence}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_coherence.get("coherence_coverage_pct"),
                            "coherence_coverage_pct",
                            empty_coherence,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected coherence_coverage_pct >= 0.0: {empty_coherence}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected coherence_coverage_pct <= 100.0: {empty_coherence}",
                        )

                        # 2. Create a profile and re-verify network header coherence
                        self._create_profile(
                            conn,
                            "NetworkHeaderCoherence-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_coherence, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/network-header-coherence",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/network-header-coherence response: {after_coherence}",
                        )
                        self._assert_network_header_coherence_invariants(after_coherence)

                        after_total = self._assert_non_bool_int(
                            after_coherence.get("total_profiles"),
                            "total_profiles",
                            after_coherence,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_coherence}",
                        )
                        after_coherent = self._assert_non_bool_int(
                            after_coherence.get("coherent_profiles"),
                            "coherent_profiles",
                            after_coherence,
                        )
                        self.assertGreaterEqual(
                            after_coherent,
                            0,
                            f"Expected coherent_profiles >= 0: {after_coherence}",
                        )
                        self.assertLessEqual(
                            after_coherent,
                            after_total,
                            f"Expected coherent_profiles <= total_profiles: {after_coherence}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_coherence.get("coherence_coverage_pct"),
                            "coherence_coverage_pct",
                            after_coherence,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected coherence_coverage_pct >= 0.0: {after_coherence}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected coherence_coverage_pct <= 100.0: {after_coherence}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_media_surface_isolation(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/media-surface-isolation on an empty fleet
                        st_empty, empty_isolation, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/media-surface-isolation",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/media-surface-isolation response: {empty_isolation}",
                        )
                        self._assert_media_surface_isolation_invariants(empty_isolation)

                        empty_total = self._assert_non_bool_int(
                            empty_isolation.get("total_profiles"),
                            "total_profiles",
                            empty_isolation,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_isolation}",
                        )
                        empty_isolated = self._assert_non_bool_int(
                            empty_isolation.get("isolated_profiles"),
                            "isolated_profiles",
                            empty_isolation,
                        )
                        self.assertEqual(
                            empty_isolated,
                            0,
                            f"Expected isolated_profiles == 0 on empty fleet: {empty_isolation}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_isolation.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            empty_isolation,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {empty_isolation}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {empty_isolation}",
                        )

                        # 2. Create a profile and re-verify media surface isolation
                        self._create_profile(
                            conn,
                            "MediaSurfaceIsolation-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_isolation, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/media-surface-isolation",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/media-surface-isolation response: {after_isolation}",
                        )
                        self._assert_media_surface_isolation_invariants(after_isolation)

                        after_total = self._assert_non_bool_int(
                            after_isolation.get("total_profiles"),
                            "total_profiles",
                            after_isolation,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_isolation}",
                        )
                        after_isolated = self._assert_non_bool_int(
                            after_isolation.get("isolated_profiles"),
                            "isolated_profiles",
                            after_isolation,
                        )
                        self.assertGreaterEqual(
                            after_isolated,
                            0,
                            f"Expected isolated_profiles >= 0: {after_isolation}",
                        )
                        self.assertLessEqual(
                            after_isolated,
                            after_total,
                            f"Expected isolated_profiles <= total_profiles: {after_isolation}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_isolation.get("isolation_coverage_pct"),
                            "isolation_coverage_pct",
                            after_isolation,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected isolation_coverage_pct >= 0.0: {after_isolation}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected isolation_coverage_pct <= 100.0: {after_isolation}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_network_header_and_media_isolation_endpoints(self) -> None:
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
                        "/api/v1/privacy/network-header-coherence",
                        "/api/v1/privacy/media-surface-isolation",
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
