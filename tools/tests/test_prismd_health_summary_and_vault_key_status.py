# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Health Summary & Vault Key Status Tests."""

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


class TestPrismdHealthSummaryAndVaultKeyStatus(unittest.TestCase):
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

    def _assert_status_buckets(
        self,
        buckets: object,
        expected_total: int,
        payload: dict,
    ) -> None:
        self.assertIsInstance(
            buckets,
            (list, dict),
            f"status_buckets must be list or dict: {payload}",
        )
        if isinstance(buckets, dict):
            bucket_sum = 0
            for key, count in buckets.items():
                self.assertIsInstance(
                    key,
                    str,
                    f"status_buckets key must be str: {payload}",
                )
                self.assertTrue(
                    key.strip(),
                    f"status_buckets key must be non-empty: {payload}",
                )
                c = self._assert_non_bool_int(
                    count,
                    f"status_buckets[{key!r}]",
                    payload,
                )
                self.assertGreaterEqual(
                    c,
                    0,
                    f"status_buckets[{key!r}] must be >= 0: {payload}",
                )
                bucket_sum += c
            self.assertEqual(
                bucket_sum,
                expected_total,
                f"Expected sum(status_buckets) == {expected_total}, got {bucket_sum}: {payload}",
            )
        else:
            bucket_sum = 0
            for entry in buckets:
                self.assertIsInstance(
                    entry,
                    dict,
                    f"status_buckets element must be dict: {payload}",
                )
                c = self._assert_non_bool_int(
                    entry.get("count"),
                    "status_buckets[].count",
                    payload,
                )
                self.assertGreaterEqual(
                    c,
                    0,
                    f"status_buckets[].count must be >= 0: {entry}",
                )
                bucket_sum += c
            self.assertEqual(
                bucket_sum,
                expected_total,
                f"Expected sum(status_buckets[].count) == {expected_total}, got {bucket_sum}: {payload}",
            )

    def test_01_fleet_health_summary(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/health-summary on an empty fleet
                    st_empty, empty_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/health-summary",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/health-summary response: {empty_summary}",
                    )
                    self.assertIsInstance(empty_summary, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("total_profiles"),
                            "total_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("healthy_profiles"),
                            "healthy_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected healthy_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("warning_profiles"),
                            "warning_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected warning_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("critical_profiles"),
                            "critical_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected critical_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    empty_avg = self._assert_non_bool_number(
                        empty_summary.get("average_health_score"),
                        "average_health_score",
                        empty_summary,
                    )
                    self.assertEqual(
                        empty_avg,
                        0.0,
                        f"Expected average_health_score == 0.0 on empty fleet: {empty_summary}",
                    )
                    empty_grade = empty_summary.get("fleet_grade")
                    self.assertIsInstance(
                        empty_grade,
                        str,
                        f"fleet_grade must be str on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        empty_grade,
                        "N/A",
                        f"Expected fleet_grade == 'N/A' on empty fleet: {empty_summary}",
                    )
                    self.assertIn(
                        "status_buckets",
                        empty_summary,
                        f"Missing status_buckets on empty fleet: {empty_summary}",
                    )
                    self._assert_status_buckets(
                        empty_summary.get("status_buckets"),
                        0,
                        empty_summary,
                    )

                    # 2. Populate fleet with profiles using real-windows11-rtx4070-us
                    self._create_profile(
                        conn,
                        "HealthSummary-Win11-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "HealthSummary-Win11-2",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    # 3. Query GET /api/v1/fleet/health-summary on populated fleet
                    st_after, after_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/health-summary",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/health-summary response: {after_summary}",
                    )
                    self.assertIsInstance(after_summary, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_summary.get("total_profiles"),
                        "total_profiles",
                        after_summary,
                    )
                    healthy_profiles = self._assert_non_bool_int(
                        after_summary.get("healthy_profiles"),
                        "healthy_profiles",
                        after_summary,
                    )
                    warning_profiles = self._assert_non_bool_int(
                        after_summary.get("warning_profiles"),
                        "warning_profiles",
                        after_summary,
                    )
                    critical_profiles = self._assert_non_bool_int(
                        after_summary.get("critical_profiles"),
                        "critical_profiles",
                        after_summary,
                    )

                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_summary}",
                    )
                    self.assertGreaterEqual(
                        healthy_profiles,
                        0,
                        f"healthy_profiles must be >= 0: {after_summary}",
                    )
                    self.assertGreaterEqual(
                        warning_profiles,
                        0,
                        f"warning_profiles must be >= 0: {after_summary}",
                    )
                    self.assertGreaterEqual(
                        critical_profiles,
                        0,
                        f"critical_profiles must be >= 0: {after_summary}",
                    )
                    self.assertEqual(
                        healthy_profiles + warning_profiles + critical_profiles,
                        total_profiles,
                        f"Expected healthy + warning + critical == total_profiles: {after_summary}",
                    )

                    avg_score = self._assert_non_bool_number(
                        after_summary.get("average_health_score"),
                        "average_health_score",
                        after_summary,
                    )
                    self.assertGreaterEqual(
                        avg_score,
                        0.0,
                        f"average_health_score must be >= 0.0: {after_summary}",
                    )
                    self.assertLessEqual(
                        avg_score,
                        100.0,
                        f"average_health_score must be <= 100.0: {after_summary}",
                    )

                    fleet_grade = after_summary.get("fleet_grade")
                    self.assertIsInstance(
                        fleet_grade,
                        str,
                        f"fleet_grade must be str: {after_summary}",
                    )
                    self.assertTrue(
                        fleet_grade.strip(),
                        f"fleet_grade must be non-empty: {after_summary}",
                    )
                    self.assertNotEqual(
                        fleet_grade,
                        "N/A",
                        f"Expected fleet_grade != 'N/A' on populated fleet: {after_summary}",
                    )

                    self.assertIn(
                        "status_buckets",
                        after_summary,
                        f"Missing status_buckets on populated fleet: {after_summary}",
                    )
                    self._assert_status_buckets(
                        after_summary.get("status_buckets"),
                        total_profiles,
                        after_summary,
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_vault_key_status(self) -> None:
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
                    # 1. Query GET /api/v1/vault/key-status on fresh daemon
                    st, key_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/vault/key-status",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/vault/key-status response: {key_status}",
                    )
                    self.assertIsInstance(key_status, dict)

                    self.assertEqual(
                        key_status.get("cipher_suite"),
                        "AES-256-GCM",
                        f"Expected cipher_suite == 'AES-256-GCM': {key_status}",
                    )
                    self.assertEqual(
                        key_status.get("kdf"),
                        "PBKDF2-HMAC-SHA256",
                        f"Expected kdf == 'PBKDF2-HMAC-SHA256': {key_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            key_status.get("key_bits"),
                            "key_bits",
                            key_status,
                        ),
                        256,
                        f"Expected key_bits == 256: {key_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            key_status.get("nonce_bits"),
                            "nonce_bits",
                            key_status,
                        ),
                        96,
                        f"Expected nonce_bits == 96: {key_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            key_status.get("tag_bits"),
                            "tag_bits",
                            key_status,
                        ),
                        128,
                        f"Expected tag_bits == 128: {key_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            key_status.get("profile_count"),
                            "profile_count",
                            key_status,
                        ),
                        0,
                        f"Expected profile_count == 0 on fresh daemon: {key_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            key_status.get("snapshot_count"),
                            "snapshot_count",
                            key_status,
                        ),
                        0,
                        f"Expected snapshot_count == 0 on fresh daemon: {key_status}",
                    )
                    self.assertIs(
                        key_status.get("data_dir_ready"),
                        True,
                        f"Expected data_dir_ready == True: {key_status}",
                    )
                    self.assertIs(
                        key_status.get("zero_knowledge_enforced"),
                        True,
                        f"Expected zero_knowledge_enforced == True: {key_status}",
                    )

                    # 2. Create a profile and verify profile_count increments
                    self._create_profile(
                        conn,
                        "VaultKeyStatus-Win11-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    st_after, after_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/vault/key-status",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/vault/key-status response after profile creation: {after_status}",
                    )
                    self.assertIsInstance(after_status, dict)

                    self.assertEqual(
                        after_status.get("cipher_suite"),
                        "AES-256-GCM",
                        f"Expected cipher_suite == 'AES-256-GCM': {after_status}",
                    )
                    self.assertEqual(
                        after_status.get("kdf"),
                        "PBKDF2-HMAC-SHA256",
                        f"Expected kdf == 'PBKDF2-HMAC-SHA256': {after_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_status.get("key_bits"),
                            "key_bits",
                            after_status,
                        ),
                        256,
                        f"Expected key_bits == 256: {after_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_status.get("nonce_bits"),
                            "nonce_bits",
                            after_status,
                        ),
                        96,
                        f"Expected nonce_bits == 96: {after_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_status.get("tag_bits"),
                            "tag_bits",
                            after_status,
                        ),
                        128,
                        f"Expected tag_bits == 128: {after_status}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_status.get("profile_count"),
                            "profile_count",
                            after_status,
                        ),
                        1,
                        f"Expected profile_count == 1 after creating a profile: {after_status}",
                    )
                    self.assertGreaterEqual(
                        self._assert_non_bool_int(
                            after_status.get("snapshot_count"),
                            "snapshot_count",
                            after_status,
                        ),
                        0,
                        f"Expected snapshot_count >= 0: {after_status}",
                    )
                    self.assertIs(
                        after_status.get("data_dir_ready"),
                        True,
                        f"Expected data_dir_ready == True: {after_status}",
                    )
                    self.assertIs(
                        after_status.get("zero_knowledge_enforced"),
                        True,
                        f"Expected zero_knowledge_enforced == True: {after_status}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_health_summary_and_vault_key_status_endpoints(self) -> None:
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
                    "/api/v1/fleet/health-summary",
                    "/api/v1/vault/key-status",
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
