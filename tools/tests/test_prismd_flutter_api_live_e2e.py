#!/usr/bin/env python3
# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Live loopback E2E contract verifier for Flutter Desktop PrismApiClient.

Extracts all /api/v1/* endpoints from app/lib/core/api/prism_api_client.dart
and verifies them against a live isolated ./daemon/prismd instance:
  1. All static GET endpoints return HTTP 200 with valid JSON.
  2. Core POST action endpoints (AES-256-GCM vault encrypt/decrypt, RFC 6238 TOTP,
     proxy validate/bulk-parse) round-trip cleanly.
  3. All 9 parameterized Flutter profile sub-resources & anchor routes work live.
  4. Loopback security perimeter rejects foreign Host and cross-site Sec-Fetch-Site.
"""

from __future__ import annotations

import json
import re
import socket
import subprocess
import tempfile
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
PRISMD_BIN = REPO_ROOT / "daemon" / "prismd"
DART_CLIENT = REPO_ROOT / "app" / "lib" / "core" / "api" / "prism_api_client.dart"

POST_ONLY_STATIC_PATHS = {
    "/api/v1/bundles/verify",
    "/api/v1/captures/import",
    "/api/v1/engines/register",
    "/api/v1/profiles/export-encrypted",
    "/api/v1/profiles/import-encrypted",
    "/api/v1/proxies/bulk-parse",
    "/api/v1/proxies/probe",
    "/api/v1/proxies/start",
    "/api/v1/proxies/stop",
    "/api/v1/proxies/validate",
    "/api/v1/vault/decrypt",
    "/api/v1/vault/encrypt",
    "/api/v1/vault/parse-cookies",
    "/api/v1/vault/totp",
}


def _find_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def _extract_dart_static_get_paths() -> list[str]:
    text = DART_CLIENT.read_text(encoding="utf-8")
    raw_paths = sorted(set(re.findall(r"['\"](/api/v1/[^'\"]+)['\"]", text)))
    return [
        p
        for p in raw_paths
        if "$" not in p and "?" not in p and p not in POST_ONLY_STATIC_PATHS
    ]


class TestPrismdFlutterApiLiveE2E(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        if not PRISMD_BIN.exists():
            raise unittest.SkipTest("daemon/prismd binary not built")
        cls._tmpdir = tempfile.TemporaryDirectory(prefix="prismd_flutter_e2e_")
        cls.port = _find_free_port()
        cls.base_url = f"http://127.0.0.1:{cls.port}"
        cls.proc = subprocess.Popen(
            [
                str(PRISMD_BIN),
                "--host",
                "127.0.0.1",
                "--port",
                str(cls.port),
                "--data-dir",
                cls._tmpdir.name,
            ],
            cwd=str(REPO_ROOT),
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        deadline = time.time() + 10.0
        while time.time() < deadline:
            try:
                with urllib.request.urlopen(f"{cls.base_url}/api/v1/health", timeout=0.5) as resp:
                    if resp.status == 200:
                        return
            except Exception:
                time.sleep(0.05)
        cls.tearDownClass()
        raise RuntimeError("prismd failed to start within 10s")

    @classmethod
    def tearDownClass(cls) -> None:
        proc = getattr(cls, "proc", None)
        if proc is not None and proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
        tmpdir = getattr(cls, "_tmpdir", None)
        if tmpdir is not None:
            tmpdir.cleanup()

    def _request(
        self,
        method: str,
        path: str,
        body: dict | None = None,
        extra_headers: dict[str, str] | None = None,
    ) -> tuple[int, dict | list | str]:
        data = None if body is None else json.dumps(body).encode("utf-8")
        headers = {"Host": f"127.0.0.1:{self.port}"}
        if data is not None:
            headers["Content-Type"] = "application/json"
        if extra_headers:
            headers.update(extra_headers)
        req = urllib.request.Request(
            f"{self.base_url}{path}", data=data, headers=headers, method=method
        )
        try:
            with urllib.request.urlopen(req, timeout=3.0) as resp:
                raw = resp.read().decode("utf-8")
                return resp.status, json.loads(raw)
        except urllib.error.HTTPError as exc:
            raw = exc.read().decode("utf-8", errors="replace")
            try:
                return exc.code, json.loads(raw)
            except Exception:
                return exc.code, raw

    def test_all_flutter_static_get_endpoints_return_200_json(self) -> None:
        paths = _extract_dart_static_get_paths()
        self.assertGreaterEqual(len(paths), 140)
        failures: list[tuple[str, int]] = []
        for path in paths:
            status, payload = self._request("GET", path)
            if status != 200 or not isinstance(payload, (dict, list)):
                failures.append((path, status))
        self.assertEqual(failures, [], f"Flutter GET endpoint failures: {failures}")

    def test_flutter_post_action_endpoints_roundtrip(self) -> None:
        # AES-256-GCM vault encrypt -> decrypt round-trip (matches Dart PrismApiClient contract)
        st, enc = self._request(
            "POST",
            "/api/v1/vault/encrypt",
            {"passphrase": "prism-e2e-passphrase", "plaintext": "hello-flutter"},
        )
        self.assertEqual(st, 200, f"vault/encrypt failed: {enc}")
        self.assertIsInstance(enc, dict)
        st, dec = self._request(
            "POST",
            "/api/v1/vault/decrypt",
            {
                "salt_hex": enc.get("salt_hex", ""),
                "iv_hex": enc.get("iv_hex", ""),
                "tag_hex": enc.get("tag_hex", ""),
                "ciphertext_hex": enc.get("ciphertext_hex", ""),
                "passphrase": "prism-e2e-passphrase",
            },
        )
        self.assertEqual(st, 200, f"vault/decrypt failed: {dec}")
        self.assertEqual(dec.get("plaintext"), "hello-flutter")

        # TOTP RFC 6238 generation
        st, totp = self._request(
            "POST",
            "/api/v1/vault/totp",
            {"secret": "JBSWY3DPEHPK3PXP"},
        )
        self.assertEqual(st, 200, f"vault/totp failed: {totp}")
        self.assertEqual(len(str(totp.get("code", ""))), 6)

        # Proxy validate & bulk-parse
        st, pv = self._request(
            "POST",
            "/api/v1/proxies/validate",
            {"proxy_url": "socks5h://user:pass@127.0.0.1:1080"},
        )
        self.assertEqual(st, 200, f"proxies/validate failed: {pv}")

        st, bp = self._request(
            "POST",
            "/api/v1/proxies/bulk-parse",
            {"text": "http://127.0.0.1:8080\nsocks5://127.0.0.1:1080"},
        )
        self.assertEqual(st, 200, f"proxies/bulk-parse failed: {bp}")

    def test_flutter_parameterized_profile_and_anchor_routes(self) -> None:
        # Create profile
        st, created = self._request(
            "POST",
            "/api/v1/profiles",
            {"name": "flutter-e2e-profile", "os": "linux", "engine": "chromium"},
        )
        self.assertIn(st, (200, 201), f"create profile failed: {created}")
        pid = created.get("id") or created.get("profile", {}).get("id")
        self.assertTrue(pid, f"missing profile id in {created}")

        # Set profile metadata first (matches PrismApiClient.setProfileMeta)
        st, _ = self._request(
            "POST",
            f"/api/v1/profiles/{pid}/meta",
            {"group": "qa", "tags": ["flutter", "e2e"], "notes": "live contract check"},
        )
        self.assertEqual(st, 200)

        # Verify all 9 parameterized Flutter profile GET sub-resources
        for sub in (
            "/snapshots",
            "/meta",
            "/bundle",
            "/validate",
            "/preflight",
            "/clone-plan",
            "/export-plan",
            "/health-score",
            "/activity",
        ):
            st, body = self._request("GET", f"/api/v1/profiles/{pid}{sub}")
            self.assertEqual(st, 200, f"GET /api/v1/profiles/{pid}{sub} -> {st}: {body}")

        # Anchor recommend endpoint
        st, rec = self._request(
            "GET", "/api/v1/anchors/recommend?os=linux&gpu=mesa&limit=3"
        )
        self.assertEqual(st, 200, f"anchors/recommend failed: {rec}")

        # Delete created profile cleanly
        st, _ = self._request("DELETE", f"/api/v1/profiles/{pid}")
        self.assertIn(st, (200, 204))

    def test_loopback_perimeter_guards(self) -> None:
        st, _ = self._request(
            "GET", "/api/v1/health", extra_headers={"Host": "evil.example:17777"}
        )
        self.assertEqual(st, 403)

        st, _ = self._request(
            "GET", "/api/v1/health", extra_headers={"Sec-Fetch-Site": "cross-site"}
        )
        self.assertEqual(st, 403)


if __name__ == "__main__":
    unittest.main()
