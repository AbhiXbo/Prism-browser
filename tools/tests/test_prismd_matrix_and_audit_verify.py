# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Anchors Matrix & Audit Log Verification Tests."""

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
_HEX_CHARS = frozenset("0123456789abcdefABCDEF")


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


class TestPrismdMatrixAndAuditVerify(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_anchors_matrix_empty_and_populated(self) -> None:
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
                    # 1. Initial anchors matrix on empty profile store
                    st_init, data_init, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/matrix",
                    )
                    self.assertEqual(
                        st_init,
                        200,
                        f"Unexpected GET /api/v1/anchors/matrix (initial) response: {data_init}",
                    )
                    self.assertIsInstance(data_init, dict)
                    total_anchors_init = self._assert_non_bool_int(
                        data_init.get("total_anchors"),
                        "total_anchors",
                        data_init,
                    )
                    self.assertGreaterEqual(
                        total_anchors_init,
                        100,
                        f"Expected total_anchors >= 100: {data_init}",
                    )

                    # 2. Create one profile bound to a real anchor and one with an unknown anchor
                    st_p1, prof_known, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Matrix-Known-Anchor",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p1,
                        201,
                        f"Known-anchor profile creation failed: {prof_known}",
                    )
                    pid_known = str(prof_known.get("id", ""))
                    self.assertTrue(
                        pid_known.startswith("prof-"),
                        f"Unexpected known-anchor profile id: {prof_known}",
                    )

                    st_p2, prof_unknown, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Matrix-Unknown-Anchor",
                            "anchor_id": "unknown-matrix-anchor-999",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p2,
                        201,
                        f"Unknown-anchor profile creation failed: {prof_unknown}",
                    )
                    pid_unknown = str(prof_unknown.get("id", ""))
                    self.assertTrue(
                        pid_unknown.startswith("prof-"),
                        f"Unexpected unknown-anchor profile id: {prof_unknown}",
                    )

                    # 3. Verify populated anchors matrix
                    st_pop, data_pop, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/matrix",
                    )
                    self.assertEqual(
                        st_pop,
                        200,
                        f"Unexpected GET /api/v1/anchors/matrix (populated) response: {data_pop}",
                    )
                    self.assertIsInstance(data_pop, dict)

                    total_anchors = self._assert_non_bool_int(
                        data_pop.get("total_anchors"),
                        "total_anchors",
                        data_pop,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        100,
                        f"Expected total_anchors >= 100: {data_pop}",
                    )

                    total_active = self._assert_non_bool_int(
                        data_pop.get("total_active_profiles"),
                        "total_active_profiles",
                        data_pop,
                    )
                    self.assertEqual(
                        total_active,
                        2,
                        f"Expected total_active_profiles == 2: {data_pop}",
                    )

                    bound_active = self._assert_non_bool_int(
                        data_pop.get("bound_active_profiles"),
                        "bound_active_profiles",
                        data_pop,
                    )
                    self.assertEqual(
                        bound_active,
                        1,
                        f"Expected bound_active_profiles == 1: {data_pop}",
                    )

                    unbound_active = self._assert_non_bool_int(
                        data_pop.get("unbound_active_profiles"),
                        "unbound_active_profiles",
                        data_pop,
                    )
                    self.assertEqual(
                        unbound_active,
                        1,
                        f"Expected unbound_active_profiles == 1: {data_pop}",
                    )

                    rows = data_pop.get("rows")
                    self.assertIsInstance(rows, list, f"rows must be list: {data_pop}")
                    self.assertGreaterEqual(
                        len(rows),
                        1,
                        f"Expected non-empty rows list: {data_pop}",
                    )
                    for row in rows:
                        self.assertIsInstance(row, dict, f"Each row must be dict: {row}")
                        self.assertIn("os_family", row, f"Missing os_family in row: {row}")
                        self.assertIsInstance(
                            row.get("os_family"),
                            str,
                            f"os_family must be str: {row}",
                        )
                        self.assertTrue(
                            row.get("os_family"),
                            f"os_family must be non-empty: {row}",
                        )
                        self.assertIn(
                            "available_anchors",
                            row,
                            f"Missing available_anchors in row: {row}",
                        )
                        avail = self._assert_non_bool_int(
                            row.get("available_anchors"),
                            "available_anchors",
                            row,
                        )
                        self.assertGreaterEqual(avail, 0, f"available_anchors < 0: {row}")

                        self.assertIn(
                            "bound_profiles",
                            row,
                            f"Missing bound_profiles in row: {row}",
                        )
                        bound = self._assert_non_bool_int(
                            row.get("bound_profiles"),
                            "bound_profiles",
                            row,
                        )
                        self.assertGreaterEqual(bound, 0, f"bound_profiles < 0: {row}")

                        self.assertIn(
                            "by_gpu_vendor",
                            row,
                            f"Missing by_gpu_vendor in row: {row}",
                        )
                        self.assertIsInstance(
                            row.get("by_gpu_vendor"),
                            dict,
                            f"by_gpu_vendor must be dict: {row}",
                        )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_audit_logs_verify_after_profile_creation(self) -> None:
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
                    # 1. Create a profile so the audit log has at least one entry
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "AuditVerify-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof}")

                    # 2. Verify audit log hash chain and summary metrics
                    st_verify, data_verify, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/verify",
                    )
                    self.assertEqual(
                        st_verify,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/verify response: {data_verify}",
                    )
                    self.assertIsInstance(data_verify, dict)
                    self.assertIs(
                        data_verify.get("chain_valid"),
                        True,
                        f"Expected chain_valid is True: {data_verify}",
                    )

                    total_entries = self._assert_non_bool_int(
                        data_verify.get("total_entries"),
                        "total_entries",
                        data_verify,
                    )
                    self.assertGreaterEqual(
                        total_entries,
                        1,
                        f"Expected total_entries >= 1: {data_verify}",
                    )

                    distinct_event_types = self._assert_non_bool_int(
                        data_verify.get("distinct_event_types"),
                        "distinct_event_types",
                        data_verify,
                    )
                    self.assertGreaterEqual(
                        distinct_event_types,
                        1,
                        f"Expected distinct_event_types >= 1: {data_verify}",
                    )

                    event_type_counts = data_verify.get("event_type_counts")
                    self.assertIsInstance(
                        event_type_counts,
                        dict,
                        f"event_type_counts must be dict: {data_verify}",
                    )

                    head_hash = data_verify.get("head_hash")
                    self.assertIsInstance(
                        head_hash,
                        str,
                        f"head_hash must be str: {data_verify}",
                    )
                    self.assertEqual(
                        len(head_hash),
                        64,
                        f"Expected len(head_hash) == 64: {data_verify}",
                    )
                    self.assertTrue(
                        all(ch in _HEX_CHARS for ch in head_hash),
                        f"Expected hex SHA-256 head_hash: {data_verify}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_matrix_and_audit_verify_endpoints(self) -> None:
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
                    "/api/v1/anchors/matrix",
                    "/api/v1/audit-logs/verify",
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
