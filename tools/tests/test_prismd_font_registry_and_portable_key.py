# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Font Registry Status & Vault Portable Key Status Tests."""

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


class TestPrismdFontRegistryAndPortableKey(unittest.TestCase):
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
            f"Snapshot creation failed for '{profile_id}': {snap}",
        )
        snapshot_id = str(snap.get("snapshot_id", ""))
        self.assertTrue(
            snapshot_id,
            f"Missing snapshot_id for '{profile_id}': {snap}",
        )
        return snapshot_id

    def _extract_registered_pack_names(
        self,
        registered_packs: object,
        payload: dict,
    ) -> set[str]:
        self.assertIsInstance(
            registered_packs,
            (list, dict),
            f"registered_packs must be list or dict: {payload}",
        )
        found: set[str] = set()
        if isinstance(registered_packs, dict):
            for key in registered_packs.keys():
                self.assertIsInstance(
                    key,
                    str,
                    f"registered_packs key must be str: {payload}",
                )
                found.add(key.strip().lower())
        else:
            for entry in registered_packs:
                if isinstance(entry, str):
                    found.add(entry.strip().lower())
                elif isinstance(entry, dict):
                    pack_name = (
                        entry.get("os_family")
                        or entry.get("os")
                        or entry.get("family")
                        or entry.get("pack")
                        or entry.get("id")
                        or entry.get("name")
                        or ""
                    )
                    self.assertIsInstance(
                        pack_name,
                        str,
                        f"registered_packs entry identifier must be str: {entry}",
                    )
                    if pack_name:
                        found.add(pack_name.strip().lower())
                else:
                    self.fail(
                        f"registered_packs element must be str or dict, got {type(entry).__name__}: {payload}"
                    )
        return found

    def _assert_portable_key_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertEqual(
            payload.get("portable_key_version"),
            "prism-pk-v1",
            f"Expected portable_key_version == 'prism-pk-v1': {payload}",
        )
        self.assertEqual(
            payload.get("key_derivation"),
            "HKDF-SHA256+PBKDF2",
            f"Expected key_derivation == 'HKDF-SHA256+PBKDF2': {payload}",
        )
        self.assertEqual(
            payload.get("cipher"),
            "AES-256-GCM",
            f"Expected cipher == 'AES-256-GCM': {payload}",
        )
        self.assertIs(
            payload.get("machine_binding_disabled"),
            True,
            f"Expected machine_binding_disabled == True: {payload}",
        )
        self.assertIs(
            payload.get("cross_device_sync_compatible"),
            True,
            f"Expected cross_device_sync_compatible == True: {payload}",
        )

    def test_01_fonts_registry_status(self) -> None:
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
                    st, status_doc, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fonts/registry-status",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/fonts/registry-status response: {status_doc}",
                    )
                    self.assertIsInstance(status_doc, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            status_doc.get("os_families_supported"),
                            "os_families_supported",
                            status_doc,
                        ),
                        4,
                        f"Expected os_families_supported == 4: {status_doc}",
                    )
                    self.assertIs(
                        status_doc.get("cross_os_isolation_enforced"),
                        True,
                        f"Expected cross_os_isolation_enforced == True: {status_doc}",
                    )
                    total_expected_fonts = self._assert_non_bool_int(
                        status_doc.get("total_expected_fonts"),
                        "total_expected_fonts",
                        status_doc,
                    )
                    self.assertGreater(
                        total_expected_fonts,
                        0,
                        f"Expected total_expected_fonts > 0: {status_doc}",
                    )

                    registered_packs = status_doc.get("registered_packs")
                    found_packs = self._extract_registered_pack_names(
                        registered_packs,
                        status_doc,
                    )
                    required_packs = {"windows", "macos", "linux", "android"}
                    self.assertTrue(
                        required_packs.issubset(found_packs),
                        f"Expected registered_packs to contain {sorted(required_packs)}, got {sorted(found_packs)}: {status_doc}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_vault_portable_key_status(self) -> None:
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
                    # 1. Query GET /api/v1/vault/portable-key-status on an empty fleet
                    st_empty, empty_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/vault/portable-key-status",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/vault/portable-key-status response: {empty_status}",
                    )
                    self._assert_portable_key_invariants(empty_status)

                    empty_readiness = self._assert_non_bool_number(
                        empty_status.get("portable_readiness_pct"),
                        "portable_readiness_pct",
                        empty_status,
                    )
                    self.assertEqual(
                        empty_readiness,
                        100.0,
                        f"Expected portable_readiness_pct == 100.0 on empty fleet: {empty_status}",
                    )

                    # 2. Create a profile and take a snapshot, then re-verify portable key status
                    profile_id = self._create_profile(
                        conn,
                        "PortableKey-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_snapshot(
                        conn,
                        profile_id,
                        "portable-key-baseline",
                    )

                    st_after, after_status, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/vault/portable-key-status",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected populated GET /api/v1/vault/portable-key-status response: {after_status}",
                    )
                    self._assert_portable_key_invariants(after_status)

                    after_readiness = self._assert_non_bool_number(
                        after_status.get("portable_readiness_pct"),
                        "portable_readiness_pct",
                        after_status,
                    )
                    self.assertGreater(
                        after_readiness,
                        0.0,
                        f"Expected portable_readiness_pct > 0.0 after creating profile and snapshot: {after_status}",
                    )
                    self.assertLessEqual(
                        after_readiness,
                        100.0,
                        f"Expected portable_readiness_pct <= 100.0 after creating profile and snapshot: {after_status}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_font_registry_and_portable_key_endpoints(self) -> None:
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
                    "/api/v1/fonts/registry-status",
                    "/api/v1/vault/portable-key-status",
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
