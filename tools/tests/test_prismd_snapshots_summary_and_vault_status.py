# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Snapshots Summary & Vault Status Tests."""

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


class TestPrismdSnapshotsSummaryAndVaultStatus(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _create_profile(
        self,
        conn: http.client.HTTPConnection,
        name: str,
        anchor_id: str = "real-windows11-rtx4070-us",
    ) -> str:
        status, prof, _ = _request_json(
            conn,
            "POST",
            "/api/v1/profiles",
            {
                "name": name,
                "anchor_id": anchor_id,
            },
        )
        self.assertEqual(
            status,
            201,
            f"Profile '{name}' creation failed: {prof}",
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

    def test_01_snapshots_summary(self) -> None:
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
                    # 1. Create 2 profiles bound to real-windows11-rtx4070-us
                    pid1 = self._create_profile(
                        conn,
                        "SnapshotsSummary-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    pid2 = self._create_profile(
                        conn,
                        "SnapshotsSummary-Profile-2",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Create 2 snapshots on profile 1 and 0 on profile 2
                    self._create_snapshot(conn, pid1, "summary-snap-1")
                    self._create_snapshot(conn, pid1, "summary-snap-2")

                    # 3. Query GET /api/v1/snapshots/summary and verify aggregate fields
                    st_sum, summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/snapshots/summary",
                    )
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/snapshots/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_active_profiles = self._assert_non_bool_int(
                        summary.get("total_active_profiles"),
                        "total_active_profiles",
                        summary,
                    )
                    self.assertEqual(
                        total_active_profiles,
                        2,
                        f"Expected total_active_profiles == 2: {summary}",
                    )

                    profiles_with_snapshots = self._assert_non_bool_int(
                        summary.get("profiles_with_snapshots"),
                        "profiles_with_snapshots",
                        summary,
                    )
                    self.assertEqual(
                        profiles_with_snapshots,
                        1,
                        f"Expected profiles_with_snapshots == 1: {summary}",
                    )

                    profiles_without_snapshots = self._assert_non_bool_int(
                        summary.get("profiles_without_snapshots"),
                        "profiles_without_snapshots",
                        summary,
                    )
                    self.assertEqual(
                        profiles_without_snapshots,
                        1,
                        f"Expected profiles_without_snapshots == 1: {summary}",
                    )

                    total_snapshots = self._assert_non_bool_int(
                        summary.get("total_snapshots"),
                        "total_snapshots",
                        summary,
                    )
                    self.assertEqual(
                        total_snapshots,
                        2,
                        f"Expected total_snapshots == 2: {summary}",
                    )

                    max_snapshots_per_profile = self._assert_non_bool_int(
                        summary.get("max_snapshots_per_profile"),
                        "max_snapshots_per_profile",
                        summary,
                    )
                    self.assertEqual(
                        max_snapshots_per_profile,
                        2,
                        f"Expected max_snapshots_per_profile == 2: {summary}",
                    )

                    by_profile = summary.get("by_profile")
                    self.assertIsInstance(
                        by_profile,
                        dict,
                        f"by_profile must be dict: {summary}",
                    )
                    self.assertIn(
                        pid1,
                        by_profile,
                        f"Expected '{pid1}' in by_profile: {summary}",
                    )
                    self.assertIn(
                        pid2,
                        by_profile,
                        f"Expected '{pid2}' in by_profile: {summary}",
                    )

                    pid1_count = self._assert_non_bool_int(
                        by_profile.get(pid1),
                        f"by_profile[{pid1}]",
                        summary,
                    )
                    self.assertEqual(
                        pid1_count,
                        2,
                        f"Expected by_profile['{pid1}'] == 2: {summary}",
                    )

                    pid2_count = self._assert_non_bool_int(
                        by_profile.get(pid2),
                        f"by_profile[{pid2}]",
                        summary,
                    )
                    self.assertEqual(
                        pid2_count,
                        0,
                        f"Expected by_profile['{pid2}'] == 0: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_vault_status(self) -> None:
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
                    # 1. Create a profile so the vault data directory contains persisted data
                    self._create_profile(
                        conn,
                        "VaultStatus-Profile",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Query GET /api/v1/vault/status and verify vault metadata & counts
                    st_vault, vault, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/vault/status",
                    )
                    self.assertEqual(
                        st_vault,
                        200,
                        f"Unexpected GET /api/v1/vault/status response: {vault}",
                    )
                    self.assertIsInstance(vault, dict)

                    self.assertEqual(
                        vault.get("status"),
                        "ready",
                        f"Expected status == 'ready': {vault}",
                    )
                    self.assertEqual(
                        vault.get("cipher"),
                        "AES-256-GCM",
                        f"Expected cipher == 'AES-256-GCM': {vault}",
                    )
                    self.assertEqual(
                        vault.get("kdf"),
                        "PBKDF2-HMAC-SHA256",
                        f"Expected kdf == 'PBKDF2-HMAC-SHA256': {vault}",
                    )

                    key_bits = self._assert_non_bool_int(
                        vault.get("key_bits"),
                        "key_bits",
                        vault,
                    )
                    self.assertEqual(
                        key_bits,
                        256,
                        f"Expected key_bits == 256: {vault}",
                    )

                    self.assertIs(
                        vault.get("data_dir_exists"),
                        True,
                        f"Expected data_dir_exists is True: {vault}",
                    )

                    encrypted_file_count = self._assert_non_bool_int(
                        vault.get("encrypted_file_count"),
                        "encrypted_file_count",
                        vault,
                    )
                    self.assertGreaterEqual(
                        encrypted_file_count,
                        1,
                        f"Expected encrypted_file_count >= 1: {vault}",
                    )

                    total_vault_bytes = self._assert_non_bool_int(
                        vault.get("total_vault_bytes"),
                        "total_vault_bytes",
                        vault,
                    )
                    self.assertGreater(
                        total_vault_bytes,
                        0,
                        f"Expected total_vault_bytes > 0: {vault}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_snapshots_summary_and_vault_status_endpoints(self) -> None:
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
                    "/api/v1/snapshots/summary",
                    "/api/v1/vault/status",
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
