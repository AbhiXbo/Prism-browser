# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Vault Passphrase Hygiene & Relay Circuit Entropy Audit Tests."""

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


class TestPrismdVaultHygieneAndCircuitEntropy(unittest.TestCase):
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

    def _assert_vault_passphrase_hygiene_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("argon2id_or_pbkdf2_enforced"),
            True,
            f"Expected argon2id_or_pbkdf2_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("aes256_gcm_nonce_unique"),
            True,
            f"Expected aes256_gcm_nonce_unique == True: {payload}",
        )
        self.assertIs(
            payload.get("portable_bundle_zero_plaintext"),
            True,
            f"Expected portable_bundle_zero_plaintext == True: {payload}",
        )
        self.assertIs(
            payload.get("key_zeroize_on_drop"),
            True,
            f"Expected key_zeroize_on_drop == True: {payload}",
        )

    def _assert_relay_circuit_entropy_audit_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("socks5_remote_dns_enforced"),
            True,
            f"Expected socks5_remote_dns_enforced == True: {payload}",
        )
        self.assertIs(
            payload.get("circuit_per_profile_isolated"),
            True,
            f"Expected circuit_per_profile_isolated == True: {payload}",
        )
        self.assertIs(
            payload.get("relay_ephemeral_port_randomized"),
            True,
            f"Expected relay_ephemeral_port_randomized == True: {payload}",
        )
        self.assertIs(
            payload.get("no_plaintext_proxy_leak"),
            True,
            f"Expected no_plaintext_proxy_leak == True: {payload}",
        )

    def test_01_vault_passphrase_hygiene(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/vault-passphrase-hygiene on an empty fleet
                        st_empty, empty_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/vault-passphrase-hygiene",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/vault-passphrase-hygiene response: {empty_status}",
                        )
                        self._assert_vault_passphrase_hygiene_invariants(empty_status)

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
                        empty_hygienic = self._assert_non_bool_int(
                            empty_status.get("hygienic_profiles"),
                            "hygienic_profiles",
                            empty_status,
                        )
                        self.assertEqual(
                            empty_hygienic,
                            0,
                            f"Expected hygienic_profiles == 0 on empty fleet: {empty_status}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_status.get("hygiene_pct"),
                            "hygiene_pct",
                            empty_status,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected hygiene_pct >= 0.0: {empty_status}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected hygiene_pct <= 100.0: {empty_status}",
                        )

                        # 2. Create a profile and verify vault passphrase hygiene counts update
                        self._create_profile(
                            conn,
                            "VaultHygiene-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_status, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/vault-passphrase-hygiene",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/vault-passphrase-hygiene response: {after_status}",
                        )
                        self._assert_vault_passphrase_hygiene_invariants(after_status)

                        after_total = self._assert_non_bool_int(
                            after_status.get("total_profiles"),
                            "total_profiles",
                            after_status,
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1} after creating profile: {after_status}",
                        )
                        after_hygienic = self._assert_non_bool_int(
                            after_status.get("hygienic_profiles"),
                            "hygienic_profiles",
                            after_status,
                        )
                        self.assertGreaterEqual(
                            after_hygienic,
                            0,
                            f"Expected hygienic_profiles >= 0: {after_status}",
                        )
                        self.assertLessEqual(
                            after_hygienic,
                            after_total,
                            f"Expected hygienic_profiles <= total_profiles: {after_status}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_status.get("hygiene_pct"),
                            "hygiene_pct",
                            after_status,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected hygiene_pct >= 0.0: {after_status}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected hygiene_pct <= 100.0: {after_status}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_relay_circuit_entropy_audit(self) -> None:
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
                        # 1. Query GET /api/v1/privacy/relay-circuit-entropy-audit on an empty fleet
                        st_empty, empty_report, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/relay-circuit-entropy-audit",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/privacy/relay-circuit-entropy-audit response: {empty_report}",
                        )
                        self._assert_relay_circuit_entropy_audit_invariants(empty_report)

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
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected audit_pct >= 0.0: {empty_report}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected audit_pct <= 100.0: {empty_report}",
                        )

                        # 2. Create a profile and verify relay circuit entropy audit counts update
                        self._create_profile(
                            conn,
                            "RelayCircuitAudit-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_report, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/privacy/relay-circuit-entropy-audit",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/privacy/relay-circuit-entropy-audit response: {after_report}",
                        )
                        self._assert_relay_circuit_entropy_audit_invariants(after_report)

                        after_total = self._assert_non_bool_int(
                            after_report.get("total_profiles"),
                            "total_profiles",
                            after_report,
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1} after creating profile: {after_report}",
                        )
                        after_audited = self._assert_non_bool_int(
                            after_report.get("audited_profiles"),
                            "audited_profiles",
                            after_report,
                        )
                        self.assertGreaterEqual(
                            after_audited,
                            0,
                            f"Expected audited_profiles >= 0: {after_report}",
                        )
                        self.assertLessEqual(
                            after_audited,
                            after_total,
                            f"Expected audited_profiles <= total_profiles: {after_report}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_report.get("audit_pct"),
                            "audit_pct",
                            after_report,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected audit_pct >= 0.0: {after_report}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected audit_pct <= 100.0: {after_report}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_vault_hygiene_and_circuit_entropy_endpoints(self) -> None:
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
                        "/api/v1/privacy/vault-passphrase-hygiene",
                        "/api/v1/privacy/relay-circuit-entropy-audit",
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
