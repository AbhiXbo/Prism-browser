# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd DNS Partition Audit & Shader Coherence Status Tests."""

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


class TestPrismdDnsPartitionAndShaderCoherence(unittest.TestCase):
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

    def _assert_dns_partition_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("per_profile_dns_cache_isolated"),
            True,
            f"Expected per_profile_dns_cache_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("proxy_tunnel_dns_enforced"),
            True,
            f"Expected proxy_tunnel_dns_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("host_os_dns_fallback_disabled"),
            True,
            f"Expected host_os_dns_fallback_disabled == True: {payload}",
        )

    def _assert_shader_coherence_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("webgl2_precision_anchored"),
            True,
            f"Expected webgl2_precision_anchored == True: {payload}",
        )
        self.assertIs(
            payload.get("canvas_warmup_deterministic"),
            True,
            f"Expected canvas_warmup_deterministic == True: {payload}",
        )
        self.assertIs(
            payload.get("webaudio_fft_floor_enforced"),
            True,
            f"Expected webaudio_fft_floor_enforced == True: {payload}",
        )

    def test_01_dns_partition_audit(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/dns-partition-audit on an empty fleet
                        st_empty, empty_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/dns-partition-audit",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/dns-partition-audit response: {empty_audit}",
                        )
                        self._assert_dns_partition_invariants(empty_audit)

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
                        empty_tunneled = self._assert_non_bool_int(
                            empty_audit.get("proxy_tunneled_profiles"),
                            "proxy_tunneled_profiles",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_tunneled,
                            0,
                            f"Expected proxy_tunneled_profiles == 0 on empty fleet: {empty_audit}",
                        )
                        empty_relays = self._assert_non_bool_int(
                            empty_audit.get("active_relays"),
                            "active_relays",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_relays,
                            0,
                            f"Expected active_relays == 0 on empty fleet: {empty_audit}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_audit.get("dns_isolation_coverage_pct"),
                            "dns_isolation_coverage_pct",
                            empty_audit,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected dns_isolation_coverage_pct >= 0.0: {empty_audit}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected dns_isolation_coverage_pct <= 100.0: {empty_audit}",
                        )

                        # 2. Create a profile and re-verify DNS partition audit
                        self._create_profile(
                            conn,
                            "DnsPartition-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/dns-partition-audit",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/dns-partition-audit response: {after_audit}",
                        )
                        self._assert_dns_partition_invariants(after_audit)

                        after_total = self._assert_non_bool_int(
                            after_audit.get("total_profiles"),
                            "total_profiles",
                            after_audit,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_audit}",
                        )
                        after_tunneled = self._assert_non_bool_int(
                            after_audit.get("proxy_tunneled_profiles"),
                            "proxy_tunneled_profiles",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_tunneled,
                            0,
                            f"Expected proxy_tunneled_profiles >= 0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_tunneled,
                            after_total,
                            f"Expected proxy_tunneled_profiles <= total_profiles: {after_audit}",
                        )
                        after_relays = self._assert_non_bool_int(
                            after_audit.get("active_relays"),
                            "active_relays",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_relays,
                            0,
                            f"Expected active_relays >= 0: {after_audit}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_audit.get("dns_isolation_coverage_pct"),
                            "dns_isolation_coverage_pct",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected dns_isolation_coverage_pct >= 0.0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected dns_isolation_coverage_pct <= 100.0: {after_audit}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_shader_coherence_status(self) -> None:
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
                        # 1. Query GET /api/v1/engine/shader-coherence-status on an empty fleet
                        st_empty, empty_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/engine/shader-coherence-status",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/engine/shader-coherence-status response: {empty_status}",
                        )
                        self._assert_shader_coherence_invariants(empty_status)

                        empty_total_anchors = self._assert_non_bool_int(
                            empty_status.get("total_anchors"),
                            "total_anchors",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_total_anchors,
                            0,
                            f"Expected total_anchors >= 0: {empty_status}",
                        )
                        empty_d3d11 = self._assert_non_bool_int(
                            empty_status.get("d3d11_anchors"),
                            "d3d11_anchors",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_d3d11,
                            0,
                            f"Expected d3d11_anchors >= 0: {empty_status}",
                        )
                        empty_metal = self._assert_non_bool_int(
                            empty_status.get("metal_anchors"),
                            "metal_anchors",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_metal,
                            0,
                            f"Expected metal_anchors >= 0: {empty_status}",
                        )
                        empty_vulkan = self._assert_non_bool_int(
                            empty_status.get("vulkan_anchors"),
                            "vulkan_anchors",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_vulkan,
                            0,
                            f"Expected vulkan_anchors >= 0: {empty_status}",
                        )
                        empty_opengl = self._assert_non_bool_int(
                            empty_status.get("opengl_anchors"),
                            "opengl_anchors",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_opengl,
                            0,
                            f"Expected opengl_anchors >= 0: {empty_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                empty_status.get("total_profiles"),
                                "total_profiles",
                                empty_status,
                            ),
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_status}",
                        )

                        # 2. Create 2 profiles and re-query GET /api/v1/engine/shader-coherence-status
                        self._create_profile(
                            conn,
                            "ShaderCoherence-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )
                        self._create_profile(
                            conn,
                            "ShaderCoherence-Win11-2",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/engine/shader-coherence-status",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/engine/shader-coherence-status response: {after_status}",
                        )
                        self._assert_shader_coherence_invariants(after_status)

                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("total_anchors"),
                                "total_anchors",
                                after_status,
                            ),
                            empty_total_anchors,
                            f"Expected total_anchors to remain stable: {after_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("d3d11_anchors"),
                                "d3d11_anchors",
                                after_status,
                            ),
                            empty_d3d11,
                            f"Expected d3d11_anchors to remain stable: {after_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("metal_anchors"),
                                "metal_anchors",
                                after_status,
                            ),
                            empty_metal,
                            f"Expected metal_anchors to remain stable: {after_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("vulkan_anchors"),
                                "vulkan_anchors",
                                after_status,
                            ),
                            empty_vulkan,
                            f"Expected vulkan_anchors to remain stable: {after_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("opengl_anchors"),
                                "opengl_anchors",
                                after_status,
                            ),
                            empty_opengl,
                            f"Expected opengl_anchors to remain stable: {after_status}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_status.get("total_profiles"),
                                "total_profiles",
                                after_status,
                            ),
                            2,
                            f"Expected total_profiles == 2: {after_status}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_dns_partition_and_shader_coherence_endpoints(self) -> None:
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
                        "/api/v1/privacy/dns-partition-audit",
                        "/api/v1/engine/shader-coherence-status",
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
