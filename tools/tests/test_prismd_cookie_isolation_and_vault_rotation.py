# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Cookie Isolation Audit & Vault Rotation Plan Tests."""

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


class TestPrismdCookieIsolationAndVaultRotation(unittest.TestCase):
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

    def _create_snapshot(
        self,
        conn: http.client.HTTPConnection,
        profile_id: str,
        label: str,
    ) -> str:
        encoded_pid = quote(profile_id, safe="")
        status, snap, _ = _request_json(
            conn,
            "POST",
            f"/api/v1/profiles/{encoded_pid}/snapshots",
            {"label": label},
        )
        self.assertEqual(
            status,
            201,
            f"Snapshot '{label}' creation for '{profile_id}' failed: {snap}",
        )
        sid = str(snap.get("snapshot_id", ""))
        self.assertTrue(
            sid,
            f"Missing snapshot_id for '{label}': {snap}",
        )
        return sid

    def _assert_cookie_isolation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("per_profile_db_partitioned"),
            True,
            f"Expected per_profile_db_partitioned == True: {payload}",
        )
        self.assertIs(
            payload.get("first_party_cookie_jar_enforced"),
            True,
            f"Expected first_party_cookie_jar_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("portable_cookie_key_wrapped"),
            True,
            f"Expected portable_cookie_key_wrapped == True: {payload}",
        )

    def _assert_vault_rotation_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertEqual(
            payload.get("active_cipher"),
            "AES-256-GCM",
            f"Expected active_cipher == 'AES-256-GCM': {payload}",
        )
        self.assertEqual(
            payload.get("active_kdf"),
            "HKDF-SHA256+PBKDF2",
            f"Expected active_kdf == 'HKDF-SHA256+PBKDF2': {payload}",
        )
        self.assertIs(
            payload.get("zero_downtime_supported"),
            True,
            f"Expected zero_downtime_supported == True: {payload}",
        )

    def test_01_cookie_isolation_audit(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/cookie-isolation-audit on an empty fleet
                        st_empty, empty_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/cookie-isolation-audit",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/cookie-isolation-audit response: {empty_audit}",
                        )
                        self._assert_cookie_isolation_invariants(empty_audit)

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
                        empty_jars = self._assert_non_bool_int(
                            empty_audit.get("isolated_cookie_jars"),
                            "isolated_cookie_jars",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_jars,
                            0,
                            f"Expected isolated_cookie_jars == 0 on empty fleet: {empty_audit}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_audit.get("isolation_compliance_pct"),
                            "isolation_compliance_pct",
                            empty_audit,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected isolation_compliance_pct >= 0.0: {empty_audit}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected isolation_compliance_pct <= 100.0: {empty_audit}",
                        )

                        # 2. Create a profile and re-verify cookie isolation audit
                        self._create_profile(
                            conn,
                            "CookieIsolation-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/cookie-isolation-audit",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/cookie-isolation-audit response: {after_audit}",
                        )
                        self._assert_cookie_isolation_invariants(after_audit)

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
                        after_jars = self._assert_non_bool_int(
                            after_audit.get("isolated_cookie_jars"),
                            "isolated_cookie_jars",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_jars,
                            0,
                            f"Expected isolated_cookie_jars >= 0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_jars,
                            after_total,
                            f"Expected isolated_cookie_jars <= total_profiles: {after_audit}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_audit.get("isolation_compliance_pct"),
                            "isolation_compliance_pct",
                            after_audit,
                        )
                        expected_pct = (after_jars * 100.0) / after_total
                        self.assertLess(
                            abs(after_pct - expected_pct),
                            0.1,
                            f"Expected isolation_compliance_pct ~= {expected_pct}: {after_audit}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_vault_rotation_plan(self) -> None:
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
                        # 1. Query GET /api/v1/vault/rotation-plan on an empty fleet
                        st_empty, empty_plan, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/vault/rotation-plan",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/vault/rotation-plan response: {empty_plan}",
                        )
                        self._assert_vault_rotation_invariants(empty_plan)

                        self.assertEqual(
                            self._assert_non_bool_int(
                                empty_plan.get("total_profiles"),
                                "total_profiles",
                                empty_plan,
                            ),
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_plan}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                empty_plan.get("total_snapshots"),
                                "total_snapshots",
                                empty_plan,
                            ),
                            0,
                            f"Expected total_snapshots == 0 on empty fleet: {empty_plan}",
                        )
                        empty_batch_size = self._assert_non_bool_int(
                            empty_plan.get("recommended_batch_size"),
                            "recommended_batch_size",
                            empty_plan,
                        )
                        self.assertGreater(
                            empty_batch_size,
                            0,
                            f"Expected recommended_batch_size > 0: {empty_plan}",
                        )
                        empty_batches = self._assert_non_bool_int(
                            empty_plan.get("estimated_batches"),
                            "estimated_batches",
                            empty_plan,
                        )
                        self.assertGreaterEqual(
                            empty_batches,
                            0,
                            f"Expected estimated_batches >= 0 on empty fleet: {empty_plan}",
                        )

                        # 2. Create 2 profiles and 2 snapshots on profile 1
                        pid1 = self._create_profile(
                            conn,
                            "VaultRotation-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )
                        self._create_profile(
                            conn,
                            "VaultRotation-Win11-2",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )
                        self._create_snapshot(conn, pid1, "vault-rot-snap-1")
                        self._create_snapshot(conn, pid1, "vault-rot-snap-2")

                        # 3. Re-query GET /api/v1/vault/rotation-plan
                        st_after, after_plan, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/vault/rotation-plan",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/vault/rotation-plan response: {after_plan}",
                        )
                        self._assert_vault_rotation_invariants(after_plan)

                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_plan.get("total_profiles"),
                                "total_profiles",
                                after_plan,
                            ),
                            2,
                            f"Expected total_profiles == 2: {after_plan}",
                        )
                        self.assertEqual(
                            self._assert_non_bool_int(
                                after_plan.get("total_snapshots"),
                                "total_snapshots",
                                after_plan,
                            ),
                            2,
                            f"Expected total_snapshots == 2: {after_plan}",
                        )
                        after_batch_size = self._assert_non_bool_int(
                            after_plan.get("recommended_batch_size"),
                            "recommended_batch_size",
                            after_plan,
                        )
                        self.assertGreater(
                            after_batch_size,
                            0,
                            f"Expected recommended_batch_size > 0: {after_plan}",
                        )
                        after_batches = self._assert_non_bool_int(
                            after_plan.get("estimated_batches"),
                            "estimated_batches",
                            after_plan,
                        )
                        self.assertGreaterEqual(
                            after_batches,
                            1,
                            f"Expected estimated_batches >= 1 for non-empty fleet: {after_plan}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_cookie_isolation_and_vault_rotation_endpoints(self) -> None:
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
                        "/api/v1/privacy/cookie-isolation-audit",
                        "/api/v1/vault/rotation-plan",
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
