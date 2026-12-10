# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Drift & Proxy Rotation Plan Tests."""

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


class TestPrismdDriftAndRotation(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_profiles_drift_empty_and_populated(self) -> None:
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
                    # 1. Empty store check
                    st_empty, empty_data, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/drift",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/profiles/drift response: {empty_data}",
                    )
                    self.assertIsInstance(empty_data, dict)
                    for key in (
                        "total_profiles",
                        "clean_profiles",
                        "drifted_profiles",
                        "unknown_anchor_count",
                        "os_mismatch_count",
                        "duplicate_seed_count",
                    ):
                        val = self._assert_non_bool_int(empty_data.get(key), key, empty_data)
                        self.assertEqual(val, 0, f"Expected {key} == 0 on empty store: {empty_data}")
                    self.assertIsInstance(
                        empty_data.get("findings"),
                        list,
                        f"findings must be list: {empty_data}",
                    )
                    self.assertEqual(
                        len(empty_data["findings"]),
                        0,
                        f"Expected empty findings on empty store: {empty_data}",
                    )

                    # 2. Populate store: known anchor, unknown anchor, and shared-proxy profiles
                    st_p1, prof1, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Drift-Known-Anchor",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p1, 201, f"Profile 1 creation failed: {prof1}")

                    st_p2, prof2, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Drift-Unknown-Anchor",
                            "anchor_id": "unknown-mismatched-anchor-999",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p2, 201, f"Profile 2 creation failed: {prof2}")

                    st_p3, prof3, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Drift-Shared-Proxy-Peer",
                            "anchor_id": "windows-11-rtx5090",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p3, 201, f"Profile 3 creation failed: {prof3}")

                    pid2 = str(prof2.get("id", ""))
                    pid3 = str(prof3.get("id", ""))
                    self.assertTrue(pid2.startswith("prof-"), f"Unexpected profile id: {prof2}")
                    self.assertTrue(pid3.startswith("prof-"), f"Unexpected profile id: {prof3}")

                    for pid in (pid2, pid3):
                        st_relay, relay_data, _ = _request_json(
                            conn,
                            "POST",
                            "/api/v1/proxies/start",
                            {
                                "profile_id": pid,
                                "upstream_scheme": "http",
                                "upstream_host": "203.0.113.10",
                                "upstream_port": 8080,
                                "username": "driftuser",
                                "password": "DriftSecretPassword!42",
                            },
                        )
                        self.assertEqual(
                            st_relay,
                            201,
                            f"Proxy relay start failed for {pid}: {relay_data}",
                        )

                    # 3. Populated store drift check
                    st_pop, data, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/drift",
                    )
                    self.assertEqual(
                        st_pop,
                        200,
                        f"Unexpected populated GET /api/v1/profiles/drift response: {data}",
                    )
                    self.assertIsInstance(data, dict)

                    total_profiles = self._assert_non_bool_int(
                        data.get("total_profiles"), "total_profiles", data
                    )
                    clean_profiles = self._assert_non_bool_int(
                        data.get("clean_profiles"), "clean_profiles", data
                    )
                    drifted_profiles = self._assert_non_bool_int(
                        data.get("drifted_profiles"), "drifted_profiles", data
                    )
                    unknown_anchor_count = self._assert_non_bool_int(
                        data.get("unknown_anchor_count"), "unknown_anchor_count", data
                    )
                    os_mismatch_count = self._assert_non_bool_int(
                        data.get("os_mismatch_count"), "os_mismatch_count", data
                    )
                    duplicate_seed_count = self._assert_non_bool_int(
                        data.get("duplicate_seed_count"), "duplicate_seed_count", data
                    )

                    self.assertEqual(total_profiles, 3, f"Expected total_profiles == 3: {data}")
                    self.assertGreaterEqual(
                        clean_profiles, 0, f"Expected clean_profiles >= 0: {data}"
                    )
                    self.assertGreaterEqual(
                        drifted_profiles, 1, f"Expected drifted_profiles >= 1: {data}"
                    )
                    self.assertGreaterEqual(
                        unknown_anchor_count, 1, f"Expected unknown_anchor_count >= 1: {data}"
                    )
                    self.assertGreaterEqual(
                        os_mismatch_count, 0, f"Expected os_mismatch_count >= 0: {data}"
                    )
                    self.assertGreaterEqual(
                        duplicate_seed_count, 0, f"Expected duplicate_seed_count >= 0: {data}"
                    )

                    findings = data.get("findings")
                    self.assertIsInstance(findings, list, f"findings must be list: {data}")
                    self.assertGreaterEqual(
                        len(findings), 1, f"Expected at least one drift finding: {data}"
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxies_rotation_plan_and_credential_stripping(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        secret_password = "UltraSecretProxyPassword!9876"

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
                    # Create 2 proxied profiles sharing an upstream endpoint + 1 direct profile
                    pids: list[str] = []
                    for idx, name in enumerate(
                        ("Rotation-Proxied-A", "Rotation-Proxied-B", "Rotation-Direct-C"),
                        start=1,
                    ):
                        st_cr, prof, _ = _request_json(
                            conn,
                            "POST",
                            "/api/v1/profiles",
                            {
                                "name": name,
                                "anchor_id": "windows-11-rtx4070",
                                "engine_flavor": "chromium",
                            },
                        )
                        self.assertEqual(st_cr, 201, f"Profile {idx} creation failed: {prof}")
                        pid = str(prof.get("id", ""))
                        self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof}")
                        pids.append(pid)

                    for pid in pids[:2]:
                        st_relay, relay_data, _ = _request_json(
                            conn,
                            "POST",
                            "/api/v1/proxies/start",
                            {
                                "profile_id": pid,
                                "upstream_scheme": "http",
                                "upstream_host": "198.51.100.25",
                                "upstream_port": 3128,
                                "username": "rotuser",
                                "password": secret_password,
                            },
                        )
                        self.assertEqual(
                            st_relay,
                            201,
                            f"Proxy relay start failed for {pid}: {relay_data}",
                        )

                    # Default rotation plan
                    st_default, data_default, raw_default = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/rotation-plan",
                    )
                    self.assertEqual(
                        st_default,
                        200,
                        f"Unexpected GET /api/v1/proxies/rotation-plan response: {data_default}",
                    )
                    self.assertNotIn(
                        secret_password,
                        raw_default,
                        "Proxy password leaked in GET /api/v1/proxies/rotation-plan response",
                    )
                    self.assertIsInstance(data_default, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_default.get("proxied_profiles"),
                            "proxied_profiles",
                            data_default,
                        ),
                        2,
                        f"Expected proxied_profiles == 2: {data_default}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_default.get("direct_profiles"),
                            "direct_profiles",
                            data_default,
                        ),
                        1,
                        f"Expected direct_profiles == 1: {data_default}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_default.get("unique_endpoints"),
                            "unique_endpoints",
                            data_default,
                        ),
                        1,
                        f"Expected unique_endpoints == 1: {data_default}",
                    )
                    self.assertIsInstance(
                        data_default.get("rotation_recommended"),
                        bool,
                        f"rotation_recommended must be bool: {data_default}",
                    )
                    self.assertIsInstance(
                        data_default.get("clusters"),
                        list,
                        f"clusters must be list: {data_default}",
                    )
                    self.assertGreaterEqual(
                        len(data_default["clusters"]),
                        1,
                        f"Expected at least one cluster: {data_default}",
                    )

                    # Threshold=1 rotation plan (2 profiles on 1 endpoint must recommend rotation)
                    st_thresh, data_thresh, raw_thresh = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/rotation-plan?threshold=1",
                    )
                    self.assertEqual(
                        st_thresh,
                        200,
                        f"Unexpected GET /api/v1/proxies/rotation-plan?threshold=1 response: {data_thresh}",
                    )
                    self.assertNotIn(
                        secret_password,
                        raw_thresh,
                        "Proxy password leaked in GET /api/v1/proxies/rotation-plan?threshold=1 response",
                    )
                    self.assertIsInstance(data_thresh, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_thresh.get("proxied_profiles"),
                            "proxied_profiles",
                            data_thresh,
                        ),
                        2,
                        f"Expected proxied_profiles == 2: {data_thresh}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_thresh.get("direct_profiles"),
                            "direct_profiles",
                            data_thresh,
                        ),
                        1,
                        f"Expected direct_profiles == 1: {data_thresh}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            data_thresh.get("unique_endpoints"),
                            "unique_endpoints",
                            data_thresh,
                        ),
                        1,
                        f"Expected unique_endpoints == 1: {data_thresh}",
                    )
                    self.assertIs(
                        data_thresh.get("rotation_recommended"),
                        True,
                        f"Expected rotation_recommended is True for threshold=1: {data_thresh}",
                    )
                    self.assertIsInstance(
                        data_thresh.get("clusters"),
                        list,
                        f"clusters must be list: {data_thresh}",
                    )
                    self.assertGreaterEqual(
                        len(data_thresh["clusters"]),
                        1,
                        f"Expected at least one cluster for threshold=1: {data_thresh}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_drift_and_rotation_endpoints(self) -> None:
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
                    "/api/v1/profiles/drift",
                    "/api/v1/proxies/rotation-plan",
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
