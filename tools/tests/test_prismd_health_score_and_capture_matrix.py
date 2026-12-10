# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Health Score & Capture Matrix Tests."""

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


class TestPrismdHealthScoreAndCaptureMatrix(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_profile_health_score_and_not_found(self) -> None:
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
                    # 1. Create profile 1 bound to real-windows11-rtx4070-us
                    st_p1, prof1, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "HealthScore-Valid-Win11",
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

                    # 2. Create a snapshot for profile 1
                    encoded_pid1 = quote(pid1, safe="")
                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid1}/snapshots",
                        {"label": "health-score-baseline"},
                    )
                    self.assertEqual(
                        st_snap,
                        201,
                        f"Snapshot creation failed: {snap}",
                    )
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(
                        snapshot_id,
                        f"Missing snapshot_id in response: {snap}",
                    )

                    # 3. Start an active proxy relay for profile 1
                    st_relay, relay_info, _ = _request_json(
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
                        st_relay,
                        201,
                        f"Proxy relay start failed: {relay_info}",
                    )

                    # 4. Create profile 2 with an unknown anchor
                    st_p2, prof2, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "HealthScore-Unknown-Anchor",
                            "anchor_id": "unknown-nonexistent-anchor-999",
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
                    encoded_pid2 = quote(pid2, safe="")

                    # 5. Fetch health score for profile 1
                    st_hs1, hs1, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid1}/health-score",
                    )
                    self.assertEqual(
                        st_hs1,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid1}/health-score response: {hs1}",
                    )
                    self.assertIsInstance(hs1, dict)

                    self.assertIs(
                        hs1.get("anchor_valid"),
                        True,
                        f"Expected anchor_valid is True on profile 1: {hs1}",
                    )
                    self.assertIs(
                        hs1.get("relay_active"),
                        True,
                        f"Expected relay_active is True on profile 1: {hs1}",
                    )
                    self.assertIs(
                        hs1.get("has_snapshot"),
                        True,
                        f"Expected has_snapshot is True on profile 1: {hs1}",
                    )

                    score_1 = self._assert_non_bool_int(
                        hs1.get("score"),
                        "score",
                        hs1,
                    )
                    self.assertGreaterEqual(score_1, 0, f"Expected score >= 0: {hs1}")
                    self.assertLessEqual(score_1, 100, f"Expected score <= 100: {hs1}")

                    valid_grades = {"A", "B", "C", "D", "F"}
                    self.assertIn(
                        hs1.get("grade"),
                        valid_grades,
                        f"Expected grade in {valid_grades} on profile 1: {hs1}",
                    )

                    # 6. Fetch health score for profile 2
                    st_hs2, hs2, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid2}/health-score",
                    )
                    self.assertEqual(
                        st_hs2,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid2}/health-score response: {hs2}",
                    )
                    self.assertIsInstance(hs2, dict)

                    score_2 = self._assert_non_bool_int(
                        hs2.get("score"),
                        "score",
                        hs2,
                    )
                    self.assertGreaterEqual(score_2, 0, f"Expected score >= 0: {hs2}")
                    self.assertLessEqual(score_2, 100, f"Expected score <= 100: {hs2}")
                    self.assertIn(
                        hs2.get("grade"),
                        valid_grades,
                        f"Expected grade in {valid_grades} on profile 2: {hs2}",
                    )

                    self.assertGreater(
                        score_1,
                        score_2,
                        f"Expected profile 1 score ({score_1}) > profile 2 score ({score_2}): hs1={hs1}, hs2={hs2}",
                    )

                    # 7. Unknown profile ID must return 404
                    st_404, missing, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/prof-unknown-health-score-404/health-score",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for unknown profile ID, got {st_404}: {missing}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_captures_matrix(self) -> None:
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
                    st_mat, matrix, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/captures/matrix",
                    )
                    self.assertEqual(
                        st_mat,
                        200,
                        f"Unexpected GET /api/v1/captures/matrix response: {matrix}",
                    )
                    self.assertIsInstance(matrix, dict)

                    total_captures = self._assert_non_bool_int(
                        matrix.get("total_captures"),
                        "total_captures",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        total_captures,
                        100,
                        f"Expected total_captures >= 100: {matrix}",
                    )

                    os_count = self._assert_non_bool_int(
                        matrix.get("os_count"),
                        "os_count",
                        matrix,
                    )
                    self.assertEqual(
                        os_count,
                        4,
                        f"Expected os_count == 4: {matrix}",
                    )

                    vendor_count = self._assert_non_bool_int(
                        matrix.get("vendor_count"),
                        "vendor_count",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        vendor_count,
                        4,
                        f"Expected vendor_count >= 4: {matrix}",
                    )

                    by_os = matrix.get("by_os")
                    self.assertIsInstance(
                        by_os,
                        dict,
                        f"by_os must be dict: {matrix}",
                    )

                    by_vendor = matrix.get("by_vendor")
                    self.assertIsInstance(
                        by_vendor,
                        dict,
                        f"by_vendor must be dict: {matrix}",
                    )

                    cells = matrix.get("cells")
                    self.assertIsInstance(
                        cells,
                        list,
                        f"cells must be list: {matrix}",
                    )
                    self.assertTrue(
                        len(cells) > 0,
                        f"Expected non-empty cells list: {matrix}",
                    )

                    for cell in cells:
                        self.assertIsInstance(
                            cell,
                            dict,
                            f"Each cell must be dict: {cell}",
                        )
                        for field in ("os_family", "gpu_vendor", "count"):
                            self.assertIn(
                                field,
                                cell,
                                f"Cell missing '{field}': {cell}",
                            )
                        self.assertIsInstance(
                            cell.get("os_family"),
                            str,
                            f"os_family must be str: {cell}",
                        )
                        self.assertTrue(
                            cell.get("os_family"),
                            f"os_family must be non-empty: {cell}",
                        )
                        self.assertIsInstance(
                            cell.get("gpu_vendor"),
                            str,
                            f"gpu_vendor must be str: {cell}",
                        )
                        self.assertTrue(
                            cell.get("gpu_vendor"),
                            f"gpu_vendor must be non-empty: {cell}",
                        )
                        cell_count = self._assert_non_bool_int(
                            cell.get("count"),
                            "count",
                            cell,
                        )
                        self.assertGreaterEqual(
                            cell_count,
                            0,
                            f"Expected cell count >= 0: {cell}",
                        )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_health_score_and_capture_matrix_endpoints(self) -> None:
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
                    "/api/v1/profiles/prof-security-check/health-score",
                    "/api/v1/captures/matrix",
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
