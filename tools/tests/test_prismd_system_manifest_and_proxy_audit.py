# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd System Manifest & Proxy Audit Tests."""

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


class TestPrismdSystemManifestAndProxyAudit(unittest.TestCase):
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

    def test_01_system_manifest(self) -> None:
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
                    st_manifest, manifest, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/system/manifest",
                    )
                    self.assertEqual(
                        st_manifest,
                        200,
                        f"Unexpected GET /api/v1/system/manifest response: {manifest}",
                    )
                    self.assertIsInstance(manifest, dict)

                    self.assertEqual(
                        manifest.get("version"),
                        "0.1.0-alpha.88",
                        f"Expected version == '0.1.0-alpha.88': {manifest}",
                    )
                    self.assertEqual(
                        manifest.get("architecture"),
                        "2-layer-native-cpp20-flutter",
                        f"Expected architecture == '2-layer-native-cpp20-flutter': {manifest}",
                    )
                    self.assertEqual(
                        manifest.get("license"),
                        "MIT OR Apache-2.0",
                        f"Expected license == 'MIT OR Apache-2.0': {manifest}",
                    )
                    self.assertEqual(
                        manifest.get("cpp_standard"),
                        "C++20",
                        f"Expected cpp_standard == 'C++20': {manifest}",
                    )

                    self.assertIs(
                        manifest.get("python_runtime_dependency"),
                        False,
                        f"Expected python_runtime_dependency is False: {manifest}",
                    )
                    self.assertIs(
                        manifest.get("js_injection_enabled"),
                        False,
                        f"Expected js_injection_enabled is False: {manifest}",
                    )

                    builtin_anchors = self._assert_non_bool_int(
                        manifest.get("builtin_anchors"),
                        "builtin_anchors",
                        manifest,
                    )
                    self.assertEqual(
                        builtin_anchors,
                        410,
                        f"Expected builtin_anchors == 410: {manifest}",
                    )

                    self.assertIs(
                        manifest.get("audit_chain_valid"),
                        True,
                        f"Expected audit_chain_valid is True: {manifest}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxies_audit(self) -> None:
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
                    # 1. Create 2 profiles using anchor "real-windows11-rtx4070-us"
                    pid1 = self._create_profile(
                        conn,
                        "ProxyAudit-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    pid2 = self._create_profile(
                        conn,
                        "ProxyAudit-Profile-2",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Start an authenticated relay on profile 1 only
                    st_start, relay_info, _ = _request_json(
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
                        st_start,
                        201,
                        f"Authenticated relay start failed for '{pid1}': {relay_info}",
                    )
                    self.assertIs(
                        relay_info.get("authenticated"),
                        True,
                        f"Expected authenticated is True: {relay_info}",
                    )

                    # 3. Query GET /api/v1/proxies/audit
                    st_audit, audit, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/audit",
                    )
                    self.assertEqual(
                        st_audit,
                        200,
                        f"Unexpected GET /api/v1/proxies/audit response: {audit}",
                    )
                    self.assertIsInstance(audit, dict)

                    total_active_profiles = self._assert_non_bool_int(
                        audit.get("total_active_profiles"),
                        "total_active_profiles",
                        audit,
                    )
                    self.assertEqual(
                        total_active_profiles,
                        2,
                        f"Expected total_active_profiles == 2: {audit}",
                    )

                    proxied_profiles = self._assert_non_bool_int(
                        audit.get("proxied_profiles"),
                        "proxied_profiles",
                        audit,
                    )
                    self.assertEqual(
                        proxied_profiles,
                        1,
                        f"Expected proxied_profiles == 1: {audit}",
                    )

                    direct_profiles = self._assert_non_bool_int(
                        audit.get("direct_profiles"),
                        "direct_profiles",
                        audit,
                    )
                    self.assertEqual(
                        direct_profiles,
                        1,
                        f"Expected direct_profiles == 1: {audit}",
                    )

                    coverage_pct = self._assert_non_bool_number(
                        audit.get("coverage_pct"),
                        "coverage_pct",
                        audit,
                    )
                    self.assertLess(
                        abs(coverage_pct - 50.0),
                        0.01,
                        f"Expected coverage_pct ~= 50.0: {audit}",
                    )

                    authenticated_relays = self._assert_non_bool_int(
                        audit.get("authenticated_relays"),
                        "authenticated_relays",
                        audit,
                    )
                    self.assertEqual(
                        authenticated_relays,
                        1,
                        f"Expected authenticated_relays == 1: {audit}",
                    )

                    unprotected_profile_ids = audit.get("unprotected_profile_ids")
                    self.assertIsInstance(
                        unprotected_profile_ids,
                        list,
                        f"unprotected_profile_ids must be list: {audit}",
                    )
                    self.assertEqual(
                        len(unprotected_profile_ids),
                        1,
                        f"Expected len(unprotected_profile_ids) == 1: {audit}",
                    )
                    self.assertIn(
                        pid2,
                        unprotected_profile_ids,
                        f"Expected unprotected profile '{pid2}' in unprotected_profile_ids: {audit}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_manifest_and_proxy_audit_endpoints(self) -> None:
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
                    "/api/v1/system/manifest",
                    "/api/v1/proxies/audit",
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
