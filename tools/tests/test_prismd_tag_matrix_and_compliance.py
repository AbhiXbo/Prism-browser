# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Tag Matrix & Fleet Compliance Tests."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path
from urllib.parse import quote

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


class TestPrismdTagMatrixAndCompliance(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_tags_matrix(self) -> None:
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
                    # 1. Create profile 1 and assign group + tags via metadata endpoint
                    st_p1, prof1, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "TagMatrix-Tagged-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p1,
                        201,
                        f"Profile 1 creation failed: {prof1}",
                    )
                    pid1 = str(prof1.get("id", ""))
                    self.assertTrue(
                        pid1.startswith("prof-"),
                        f"Unexpected profile 1 id: {prof1}",
                    )
                    encoded_pid1 = quote(pid1, safe="")

                    st_meta, meta_res, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid1}/meta",
                        {
                            "group_name": "ecom",
                            "tags_csv": "us,vip",
                            "notes": "tagged-profile",
                        },
                    )
                    self.assertEqual(
                        st_meta,
                        200,
                        f"Unexpected POST /api/v1/profiles/{pid1}/meta response: {meta_res}",
                    )

                    # 2. Create profile 2 and leave it untagged
                    st_p2, prof2, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "TagMatrix-Untagged-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p2,
                        201,
                        f"Profile 2 creation failed: {prof2}",
                    )
                    pid2 = str(prof2.get("id", ""))
                    self.assertTrue(
                        pid2.startswith("prof-"),
                        f"Unexpected profile 2 id: {prof2}",
                    )

                    # 3. Query GET /api/v1/tags/matrix and verify counts and maps
                    st_mat, matrix, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/tags/matrix",
                    )
                    self.assertEqual(
                        st_mat,
                        200,
                        f"Unexpected GET /api/v1/tags/matrix response: {matrix}",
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

                    tagged_profiles = self._assert_non_bool_int(
                        matrix.get("tagged_profiles"),
                        "tagged_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        tagged_profiles,
                        1,
                        f"Expected tagged_profiles == 1: {matrix}",
                    )

                    untagged_profiles = self._assert_non_bool_int(
                        matrix.get("untagged_profiles"),
                        "untagged_profiles",
                        matrix,
                    )
                    self.assertEqual(
                        untagged_profiles,
                        1,
                        f"Expected untagged_profiles == 1: {matrix}",
                    )

                    group_count = self._assert_non_bool_int(
                        matrix.get("group_count"),
                        "group_count",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        group_count,
                        1,
                        f"Expected group_count >= 1: {matrix}",
                    )

                    tag_count = self._assert_non_bool_int(
                        matrix.get("tag_count"),
                        "tag_count",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        tag_count,
                        1,
                        f"Expected tag_count >= 1: {matrix}",
                    )

                    by_group = matrix.get("by_group")
                    self.assertIsInstance(
                        by_group,
                        dict,
                        f"by_group must be dict: {matrix}",
                    )
                    self.assertIn(
                        "ecom",
                        by_group,
                        f"Expected 'ecom' in by_group: {matrix}",
                    )

                    by_tag = matrix.get("by_tag")
                    self.assertIsInstance(
                        by_tag,
                        dict,
                        f"by_tag must be dict: {matrix}",
                    )
                    self.assertIn(
                        "us",
                        by_tag,
                        f"Expected 'us' in by_tag: {matrix}",
                    )
                    self.assertIn(
                        "vip",
                        by_tag,
                        f"Expected 'vip' in by_tag: {matrix}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_fleet_compliance(self) -> None:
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
                    # 1. Create valid profiles with unique names using real-windows11-rtx4070-us
                    for idx in (1, 2):
                        st_p, prof, _ = _request_json(
                            conn,
                            "POST",
                            "/api/v1/profiles",
                            {
                                "name": f"Compliance-Valid-Win11-{idx}",
                                "anchor_id": "real-windows11-rtx4070-us",
                                "engine_flavor": "chromium",
                            },
                        )
                        self.assertEqual(
                            st_p,
                            201,
                            f"Valid profile {idx} creation failed: {prof}",
                        )
                        pid = str(prof.get("id", ""))
                        self.assertTrue(
                            pid.startswith("prof-"),
                            f"Unexpected valid profile {idx} id: {prof}",
                        )

                    # 2. Verify fleet compliance is passing (4/4 checks)
                    st_c1, comp1, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/compliance",
                    )
                    self.assertEqual(
                        st_c1,
                        200,
                        f"Unexpected GET /api/v1/fleet/compliance response: {comp1}",
                    )
                    self.assertIsInstance(comp1, dict)
                    self.assertIs(
                        comp1.get("compliant"),
                        True,
                        f"Expected compliant is True: {comp1}",
                    )

                    total_checks_1 = self._assert_non_bool_int(
                        comp1.get("total_checks"),
                        "total_checks",
                        comp1,
                    )
                    self.assertEqual(
                        total_checks_1,
                        4,
                        f"Expected total_checks == 4: {comp1}",
                    )

                    passed_checks_1 = self._assert_non_bool_int(
                        comp1.get("passed_checks"),
                        "passed_checks",
                        comp1,
                    )
                    self.assertEqual(
                        passed_checks_1,
                        4,
                        f"Expected passed_checks == 4: {comp1}",
                    )

                    failed_checks_1 = self._assert_non_bool_int(
                        comp1.get("failed_checks"),
                        "failed_checks",
                        comp1,
                    )
                    self.assertEqual(
                        failed_checks_1,
                        0,
                        f"Expected failed_checks == 0: {comp1}",
                    )

                    # 3. Create a profile with an unknown anchor and verify compliance fails
                    st_bad, bad_prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Compliance-Unknown-Anchor",
                            "anchor_id": "unknown-nonexistent-anchor-999",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_bad,
                        201,
                        f"Unknown-anchor profile creation failed: {bad_prof}",
                    )
                    bad_pid = str(bad_prof.get("id", ""))
                    self.assertTrue(
                        bad_pid.startswith("prof-"),
                        f"Unexpected unknown-anchor profile id: {bad_prof}",
                    )

                    st_c2, comp2, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/compliance",
                    )
                    self.assertEqual(
                        st_c2,
                        200,
                        f"Unexpected GET /api/v1/fleet/compliance response after bad anchor: {comp2}",
                    )
                    self.assertIsInstance(comp2, dict)
                    self.assertIs(
                        comp2.get("compliant"),
                        False,
                        f"Expected compliant is False after adding unknown anchor: {comp2}",
                    )

                    failed_checks_2 = self._assert_non_bool_int(
                        comp2.get("failed_checks"),
                        "failed_checks",
                        comp2,
                    )
                    self.assertGreaterEqual(
                        failed_checks_2,
                        1,
                        f"Expected failed_checks >= 1 after adding unknown anchor: {comp2}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_tag_matrix_and_compliance_endpoints(self) -> None:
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
                    "/api/v1/tags/matrix",
                    "/api/v1/fleet/compliance",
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
