# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd WebGL2/Canvas Blur Guard & QUIC ACK/FPI Audit Tests."""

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
) -> tuple[int, dict[str, str], str]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    if extra_headers:
        headers.update(extra_headers)
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    resp_headers = {k.lower(): v for k, v in resp.getheaders()}
    raw = resp.read().decode("utf-8", errors="replace")
    return resp.status, resp_headers, raw


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
    extra_headers: dict[str, str] | None = None,
) -> tuple[int, dict[str, str], dict, str]:
    status, resp_headers, raw = _request_raw(
        conn, method, path, payload=payload, extra_headers=extra_headers
    )
    data = json.loads(raw) if raw else {}
    return status, resp_headers, data, raw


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


class TestPrismdWebgl2CanvasBlurAndQuicAck(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_number(self, value: object, field: str, payload: dict) -> float:
        self.assertIsInstance(value, (int, float), f"{field} must be numeric: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return float(value)

    def _assert_daemon_header(self, headers: dict[str, str], path: str) -> None:
        self.assertEqual(
            headers.get("x-prism-daemon"),
            "prismd-cpp20",
            f"Expected X-Prism-Daemon: prismd-cpp20 on {path}, got headers: {headers}",
        )

    def _create_profile(
        self,
        conn: http.client.HTTPConnection,
        name: str,
        engine_flavor: str = "chromium",
        anchor_id: str = "real-windows11-rtx4070-us",
    ) -> str:
        status, _, prof, _ = _request_json(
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

    def _assert_webgl2_canvas_blur_guard_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("canvas_blur_kernel_deterministic"),
            True,
            f"Expected canvas_blur_kernel_deterministic == True: {payload}",
        )
        self.assertIs(
            payload.get("webgpu_vertex_stride_clamped"),
            True,
            f"Expected webgpu_vertex_stride_clamped == True: {payload}",
        )
        self.assertIs(
            payload.get("variable_font_axis_anchored"),
            True,
            f"Expected variable_font_axis_anchored == True: {payload}",
        )
        self.assertIs(
            payload.get("webgl2_color_attachments_clamped"),
            True,
            f"Expected webgl2_color_attachments_clamped == True: {payload}",
        )

    def _assert_quic_ack_fpi_audit_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("quic_ack_delay_exponent_clamped"),
            True,
            f"Expected quic_ack_delay_exponent_clamped == True: {payload}",
        )
        self.assertIs(
            payload.get("tls_delegated_credentials_anchored"),
            True,
            f"Expected tls_delegated_credentials_anchored == True: {payload}",
        )
        self.assertIs(
            payload.get("fenced_frame_urn_partitioned"),
            True,
            f"Expected fenced_frame_urn_partitioned == True: {payload}",
        )
        self.assertIs(
            payload.get("soft_navigation_timing_coarsened"),
            True,
            f"Expected soft_navigation_timing_coarsened == True: {payload}",
        )

    def test_01_webgl2_canvas_blur_guard(self) -> None:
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
                    path = "/api/v1/privacy/webgl2-canvas-blur-guard"
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        # 1. Query on an empty fleet
                        st_empty, hdr_empty, empty_status, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET {path} response: {empty_status}",
                        )
                        self._assert_daemon_header(hdr_empty, path)
                        self._assert_webgl2_canvas_blur_guard_invariants(empty_status)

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
                        empty_guarded = self._assert_non_bool_int(
                            empty_status.get("guarded_profiles"),
                            "guarded_profiles",
                            empty_status,
                        )
                        self.assertEqual(
                            empty_guarded,
                            0,
                            f"Expected guarded_profiles == 0 on empty fleet: {empty_status}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_status.get("guard_pct"),
                            "guard_pct",
                            empty_status,
                        )
                        self.assertAlmostEqual(
                            empty_pct,
                            100.0,
                            places=4,
                            msg=f"Expected guard_pct == 100.0 on empty fleet: {empty_status}",
                        )

                        # 2. Create a profile and verify counts and 100.0% coverage
                        self._create_profile(
                            conn,
                            "Webgl2CanvasBlurGuard-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, hdr_after, after_status, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET {path} response: {after_status}",
                        )
                        self._assert_daemon_header(hdr_after, path)
                        self._assert_webgl2_canvas_blur_guard_invariants(after_status)

                        after_total = self._assert_non_bool_int(
                            after_status.get("total_profiles"),
                            "total_profiles",
                            after_status,
                        )
                        self.assertGreaterEqual(
                            after_total,
                            1,
                            f"Expected total_profiles >= 1 after creating profile: {after_status}",
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1}: {after_status}",
                        )
                        after_guarded = self._assert_non_bool_int(
                            after_status.get("guarded_profiles"),
                            "guarded_profiles",
                            after_status,
                        )
                        self.assertEqual(
                            after_guarded,
                            after_total,
                            f"Expected guarded_profiles == total_profiles: {after_status}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_status.get("guard_pct"),
                            "guard_pct",
                            after_status,
                        )
                        self.assertAlmostEqual(
                            after_pct,
                            100.0,
                            places=4,
                            msg=f"Expected guard_pct == 100.0 after creating profile: {after_status}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_quic_ack_fpi_audit(self) -> None:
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
                    path = "/api/v1/privacy/quic-ack-fpi-audit"
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        # 1. Query on an empty fleet
                        st_empty, hdr_empty, empty_report, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET {path} response: {empty_report}",
                        )
                        self._assert_daemon_header(hdr_empty, path)
                        self._assert_quic_ack_fpi_audit_invariants(empty_report)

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
                        empty_audited = self._assert_non_bool_int(
                            empty_report.get("audited_profiles"),
                            "audited_profiles",
                            empty_report,
                        )
                        self.assertEqual(
                            empty_audited,
                            0,
                            f"Expected audited_profiles == 0 on empty fleet: {empty_report}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_report.get("audit_pct"),
                            "audit_pct",
                            empty_report,
                        )
                        self.assertAlmostEqual(
                            empty_pct,
                            100.0,
                            places=4,
                            msg=f"Expected audit_pct == 100.0 on empty fleet: {empty_report}",
                        )

                        # 2. Create a profile and verify counts and 100.0% coverage
                        self._create_profile(
                            conn,
                            "QuicAckFpiAudit-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, hdr_after, after_report, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET {path} response: {after_report}",
                        )
                        self._assert_daemon_header(hdr_after, path)
                        self._assert_quic_ack_fpi_audit_invariants(after_report)

                        after_total = self._assert_non_bool_int(
                            after_report.get("total_profiles"),
                            "total_profiles",
                            after_report,
                        )
                        self.assertGreaterEqual(
                            after_total,
                            1,
                            f"Expected total_profiles >= 1 after creating profile: {after_report}",
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1}: {after_report}",
                        )
                        after_audited = self._assert_non_bool_int(
                            after_report.get("audited_profiles"),
                            "audited_profiles",
                            after_report,
                        )
                        self.assertEqual(
                            after_audited,
                            after_total,
                            f"Expected audited_profiles == total_profiles: {after_report}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_report.get("audit_pct"),
                            "audit_pct",
                            after_report,
                        )
                        self.assertAlmostEqual(
                            after_pct,
                            100.0,
                            places=4,
                            msg=f"Expected audit_pct == 100.0 after creating profile: {after_report}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_shared_profile_reflected_by_both_endpoints(self) -> None:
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
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        self._create_profile(
                            conn,
                            "Webgl2QuicShared-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        guard_path = "/api/v1/privacy/webgl2-canvas-blur-guard"
                        st_guard, hdr_guard, guard_payload, _ = _request_json(
                            conn, "GET", guard_path, extra_headers=valid_host
                        )
                        self.assertEqual(st_guard, 200, f"GET {guard_path} failed: {guard_payload}")
                        self._assert_daemon_header(hdr_guard, guard_path)
                        self._assert_webgl2_canvas_blur_guard_invariants(guard_payload)
                        g_total = self._assert_non_bool_int(
                            guard_payload.get("total_profiles"), "total_profiles", guard_payload
                        )
                        g_guarded = self._assert_non_bool_int(
                            guard_payload.get("guarded_profiles"), "guarded_profiles", guard_payload
                        )
                        g_pct = self._assert_non_bool_number(
                            guard_payload.get("guard_pct"), "guard_pct", guard_payload
                        )
                        self.assertGreaterEqual(g_total, 1)
                        self.assertEqual(g_guarded, g_total)
                        self.assertAlmostEqual(g_pct, 100.0, places=4)

                        audit_path = "/api/v1/privacy/quic-ack-fpi-audit"
                        st_audit, hdr_audit, audit_payload, _ = _request_json(
                            conn, "GET", audit_path, extra_headers=valid_host
                        )
                        self.assertEqual(st_audit, 200, f"GET {audit_path} failed: {audit_payload}")
                        self._assert_daemon_header(hdr_audit, audit_path)
                        self._assert_quic_ack_fpi_audit_invariants(audit_payload)
                        a_total = self._assert_non_bool_int(
                            audit_payload.get("total_profiles"), "total_profiles", audit_payload
                        )
                        a_audited = self._assert_non_bool_int(
                            audit_payload.get("audited_profiles"), "audited_profiles", audit_payload
                        )
                        a_pct = self._assert_non_bool_number(
                            audit_payload.get("audit_pct"), "audit_pct", audit_payload
                        )
                        self.assertGreaterEqual(a_total, 1)
                        self.assertEqual(a_audited, a_total)
                        self.assertAlmostEqual(a_pct, 100.0, places=4)
                        self.assertEqual(g_total, a_total)
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_04_security_guards_on_webgl2_canvas_blur_and_quic_ack_endpoints(self) -> None:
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
                        "/api/v1/privacy/webgl2-canvas-blur-guard",
                        "/api/v1/privacy/quic-ack-fpi-audit",
                    )
                    for path in endpoints:
                        # Anti-DNS-rebinding: non-loopback Host header must return 403
                        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                        try:
                            st_host, _, raw_host = _request_raw(
                                conn,
                                "GET",
                                path,
                                extra_headers={"Host": "evil.example.com"},
                            )
                            self.assertEqual(
                                st_host,
                                403,
                                f"GET {path} with Host: evil.example.com returned {st_host}: {raw_host}",
                            )
                        finally:
                            conn.close()

                        # Anti-CSRF: Sec-Fetch-Site: cross-site must return 403
                        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                        try:
                            st_csrf, _, raw_csrf = _request_raw(
                                conn,
                                "GET",
                                path,
                                extra_headers={
                                    "Host": f"127.0.0.1:{port}",
                                    "Sec-Fetch-Site": "cross-site",
                                },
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
