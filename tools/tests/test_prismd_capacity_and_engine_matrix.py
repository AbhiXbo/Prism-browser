# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Capacity & Engine Matrix Tests."""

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


class TestPrismdCapacityAndEngineMatrix(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _create_profile(
        self,
        conn: http.client.HTTPConnection,
        name: str,
        engine_flavor: str,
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

    def test_01_fleet_capacity(self) -> None:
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
                    # 1. Create 2 profiles: one chromium, one gecko bound to real-windows11-rtx4070-us
                    self._create_profile(
                        conn,
                        "Capacity-Chromium-Profile",
                        "chromium",
                        "real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "Capacity-Gecko-Profile",
                        "gecko",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Query GET /api/v1/fleet/capacity with default max_profiles
                    st_cap, cap, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/capacity",
                    )
                    self.assertEqual(
                        st_cap,
                        200,
                        f"Unexpected GET /api/v1/fleet/capacity response: {cap}",
                    )
                    self.assertIsInstance(cap, dict)

                    active_profiles = self._assert_non_bool_int(
                        cap.get("active_profiles"),
                        "active_profiles",
                        cap,
                    )
                    self.assertEqual(
                        active_profiles,
                        2,
                        f"Expected active_profiles == 2: {cap}",
                    )

                    self.assertIs(
                        cap.get("saturated"),
                        False,
                        f"Expected saturated is False: {cap}",
                    )

                    max_profiles = self._assert_non_bool_int(
                        cap.get("max_profiles"),
                        "max_profiles",
                        cap,
                    )
                    profile_headroom = self._assert_non_bool_int(
                        cap.get("profile_headroom"),
                        "profile_headroom",
                        cap,
                    )
                    self.assertEqual(
                        profile_headroom,
                        max_profiles - 2,
                        f"Expected profile_headroom == max_profiles - 2: {cap}",
                    )

                    total_anchors = self._assert_non_bool_int(
                        cap.get("total_anchors"),
                        "total_anchors",
                        cap,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        100,
                        f"Expected total_anchors >= 100: {cap}",
                    )

                    unused_anchors = self._assert_non_bool_int(
                        cap.get("unused_anchors"),
                        "unused_anchors",
                        cap,
                    )
                    self.assertLessEqual(
                        unused_anchors,
                        total_anchors,
                        f"Expected unused_anchors <= total_anchors: {cap}",
                    )

                    # 3. Query GET /api/v1/fleet/capacity?max_profiles=2 and verify saturation
                    st_sat, cap_sat, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/capacity?max_profiles=2",
                    )
                    self.assertEqual(
                        st_sat,
                        200,
                        f"Unexpected GET /api/v1/fleet/capacity?max_profiles=2 response: {cap_sat}",
                    )
                    self.assertIsInstance(cap_sat, dict)

                    self.assertIs(
                        cap_sat.get("saturated"),
                        True,
                        f"Expected saturated is True when max_profiles=2: {cap_sat}",
                    )

                    headroom_sat = self._assert_non_bool_int(
                        cap_sat.get("profile_headroom"),
                        "profile_headroom",
                        cap_sat,
                    )
                    self.assertEqual(
                        headroom_sat,
                        0,
                        f"Expected profile_headroom == 0 when max_profiles=2: {cap_sat}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_engines_matrix(self) -> None:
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
                    # 1. Create 2 profiles: one chromium, one gecko
                    self._create_profile(
                        conn,
                        "EngineMatrix-Chromium-Profile",
                        "chromium",
                        "real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "EngineMatrix-Gecko-Profile",
                        "gecko",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Query GET /api/v1/engines/matrix and verify counts and flavors
                    st_mat, matrix, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/engines/matrix",
                    )
                    self.assertEqual(
                        st_mat,
                        200,
                        f"Unexpected GET /api/v1/engines/matrix response: {matrix}",
                    )
                    self.assertIsInstance(matrix, dict)

                    total_active = self._assert_non_bool_int(
                        matrix.get("total_active_profiles"),
                        "total_active_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        total_active,
                        2,
                        f"Expected total_active_profiles == 2: {matrix}",
                    )

                    flavors = matrix.get("flavors")
                    self.assertIsInstance(
                        flavors,
                        list,
                        f"flavors must be list: {matrix}",
                    )

                    flavors_by_name: dict[str, dict] = {}
                    for entry in flavors:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"Each flavor entry must be dict: {matrix}",
                        )
                        flavor_name = (
                            entry.get("flavor")
                            or entry.get("engine_flavor")
                            or entry.get("engine")
                        )
                        if isinstance(flavor_name, str):
                            flavors_by_name[flavor_name] = entry

                    self.assertIn(
                        "chromium",
                        flavors_by_name,
                        f"Expected 'chromium' in flavors: {matrix}",
                    )
                    chromium_count = self._assert_non_bool_int(
                        flavors_by_name["chromium"].get("profile_count"),
                        "chromium.profile_count",
                        flavors_by_name["chromium"],
                    )
                    self.assertEqual(
                        chromium_count,
                        1,
                        f"Expected chromium profile_count == 1: {matrix}",
                    )

                    self.assertIn(
                        "gecko",
                        flavors_by_name,
                        f"Expected 'gecko' in flavors: {matrix}",
                    )
                    gecko_count = self._assert_non_bool_int(
                        flavors_by_name["gecko"].get("profile_count"),
                        "gecko.profile_count",
                        flavors_by_name["gecko"],
                    )
                    self.assertEqual(
                        gecko_count,
                        1,
                        f"Expected gecko profile_count == 1: {matrix}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_capacity_and_engine_matrix_endpoints(self) -> None:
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
                    "/api/v1/fleet/capacity",
                    "/api/v1/engines/matrix",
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
