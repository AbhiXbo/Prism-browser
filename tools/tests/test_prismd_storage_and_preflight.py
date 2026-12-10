# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Storage Budget & Profile Preflight Tests."""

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


class TestPrismdStorageAndPreflight(unittest.TestCase):
    _BUDGET_INT_FIELDS = (
        "budget_bytes",
        "total_bytes",
        "profiles_bytes",
        "snapshots_bytes",
        "audit_bytes",
        "other_bytes",
        "file_count",
        "profile_count",
        "snapshot_count",
    )

    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_number(self, value: object, field: str, payload: dict) -> float:
        self.assertIsInstance(value, (int, float), f"{field} must be float/int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return float(value)

    def _assert_budget_payload(self, payload: dict) -> dict[str, int]:
        self.assertIsInstance(payload, dict)
        counters: dict[str, int] = {}
        for key in self._BUDGET_INT_FIELDS:
            val = self._assert_non_bool_int(payload.get(key), key, payload)
            self.assertGreaterEqual(val, 0, f"Expected {key} >= 0: {payload}")
            counters[key] = val
        util = self._assert_non_bool_number(
            payload.get("utilization_pct"), "utilization_pct", payload
        )
        self.assertGreaterEqual(util, 0.0, f"Expected utilization_pct >= 0: {payload}")
        self.assertIsInstance(
            payload.get("over_budget"),
            bool,
            f"over_budget must be bool: {payload}",
        )
        return counters

    def test_01_storage_budget_default_and_over_budget(self) -> None:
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
                    # 1. Populate store so disk usage is non-zero
                    st_p1, prof1, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Storage-Budget-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p1, 201, f"Profile creation failed: {prof1}")
                    pid = str(prof1.get("id", ""))
                    self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof1}")

                    # 2. Default GET /api/v1/storage/budget
                    st_default, data_default, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/storage/budget",
                    )
                    self.assertEqual(
                        st_default,
                        200,
                        f"Unexpected GET /api/v1/storage/budget response: {data_default}",
                    )
                    default_counters = self._assert_budget_payload(data_default)
                    self.assertGreater(
                        default_counters["budget_bytes"],
                        0,
                        f"Expected default budget_bytes > 0: {data_default}",
                    )
                    self.assertGreater(
                        default_counters["total_bytes"],
                        0,
                        f"Expected populated total_bytes > 0: {data_default}",
                    )
                    self.assertGreaterEqual(
                        default_counters["profile_count"],
                        1,
                        f"Expected profile_count >= 1: {data_default}",
                    )
                    self.assertGreaterEqual(
                        default_counters["file_count"],
                        1,
                        f"Expected file_count >= 1: {data_default}",
                    )

                    # 3. Over-budget check with ?budget_bytes=1 on populated store
                    st_over, data_over, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/storage/budget?budget_bytes=1",
                    )
                    self.assertEqual(
                        st_over,
                        200,
                        f"Unexpected GET /api/v1/storage/budget?budget_bytes=1 response: {data_over}",
                    )
                    over_counters = self._assert_budget_payload(data_over)
                    self.assertEqual(
                        over_counters["budget_bytes"],
                        1,
                        f"Expected budget_bytes == 1: {data_over}",
                    )
                    self.assertGreater(
                        over_counters["total_bytes"],
                        1,
                        f"Expected populated total_bytes > 1: {data_over}",
                    )
                    self.assertGreaterEqual(
                        over_counters["profile_count"],
                        1,
                        f"Expected profile_count >= 1: {data_over}",
                    )
                    self.assertIs(
                        data_over.get("over_budget"),
                        True,
                        f"Expected over_budget is True when budget_bytes=1: {data_over}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_profile_preflight_known_unknown_and_missing(self) -> None:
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
                    # 1. Known anchor profile -> ready=True, anchor_found=True, blockers=[]
                    st_p1, prof_known, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Preflight-Known-Anchor",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p1, 201, f"Known-anchor profile creation failed: {prof_known}")
                    pid_known = str(prof_known.get("id", ""))
                    self.assertTrue(
                        pid_known.startswith("prof-"),
                        f"Unexpected known-anchor profile id: {prof_known}",
                    )

                    st_pre_known, data_known, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{pid_known}/preflight",
                    )
                    self.assertEqual(
                        st_pre_known,
                        200,
                        f"Unexpected preflight response for known anchor: {data_known}",
                    )
                    self.assertIsInstance(data_known, dict)
                    self.assertIs(
                        data_known.get("ready"),
                        True,
                        f"Expected ready == True for known anchor: {data_known}",
                    )
                    self.assertIs(
                        data_known.get("anchor_found"),
                        True,
                        f"Expected anchor_found == True for known anchor: {data_known}",
                    )
                    self.assertEqual(
                        data_known.get("blockers"),
                        [],
                        f"Expected blockers == [] for known anchor: {data_known}",
                    )

                    # 2. Unknown anchor profile -> ready=False, anchor_found=False, len(blockers) >= 1
                    st_p2, prof_unknown, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Preflight-Unknown-Anchor",
                            "anchor_id": "unknown-preflight-anchor-999",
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

                    st_pre_unknown, data_unknown, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{pid_unknown}/preflight",
                    )
                    self.assertEqual(
                        st_pre_unknown,
                        200,
                        f"Unexpected preflight response for unknown anchor: {data_unknown}",
                    )
                    self.assertIsInstance(data_unknown, dict)
                    self.assertIs(
                        data_unknown.get("ready"),
                        False,
                        f"Expected ready == False for unknown anchor: {data_unknown}",
                    )
                    self.assertIs(
                        data_unknown.get("anchor_found"),
                        False,
                        f"Expected anchor_found == False for unknown anchor: {data_unknown}",
                    )
                    blockers = data_unknown.get("blockers")
                    self.assertIsInstance(blockers, list, f"blockers must be list: {data_unknown}")
                    self.assertGreaterEqual(
                        len(blockers),
                        1,
                        f"Expected len(blockers) >= 1 for unknown anchor: {data_unknown}",
                    )

                    # 3. Non-existent profile ID -> HTTP 404
                    st_missing, raw_missing = _request_raw(
                        conn,
                        "GET",
                        "/api/v1/profiles/prof-nonexistent-999999/preflight",
                    )
                    self.assertEqual(
                        st_missing,
                        404,
                        f"Expected 404 for non-existent profile preflight, got {st_missing}: {raw_missing}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_storage_and_preflight_endpoints(self) -> None:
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
                    st_cr, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Security-Guard-Preflight-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_cr, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof}")
                finally:
                    conn.close()

                endpoints = (
                    "/api/v1/storage/budget",
                    f"/api/v1/profiles/{pid}/preflight",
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
