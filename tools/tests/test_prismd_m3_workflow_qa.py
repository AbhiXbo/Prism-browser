# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Milestone M3 — Live End-to-End `prismd` Workflow & Security QA Suite."""

from __future__ import annotations

import http.client
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
PRISMD = ROOT / "daemon" / ("prismd.exe" if sys.platform == "win32" else "prismd")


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


class TestPrismdM3WorkflowQA(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        if not PRISMD.is_file():
            raise unittest.SkipTest("daemon/prismd binary not built")
        cls._tmpdir = tempfile.TemporaryDirectory(prefix="prismd_m3_qa_")
        cls._port = _free_port()
        env = os.environ.copy()
        env["PRISM_DATA_DIR"] = cls._tmpdir.name
        cls._proc = subprocess.Popen(
            [str(PRISMD), "--port", str(cls._port), "--data-dir", cls._tmpdir.name],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            env=env,
        )
        _wait_ready(cls._port)

    @classmethod
    def tearDownClass(cls) -> None:
        if hasattr(cls, "_proc") and cls._proc is not None:
            cls._proc.terminate()
            try:
                cls._proc.wait(timeout=3.0)
            except subprocess.TimeoutExpired:
                cls._proc.kill()
                cls._proc.wait(timeout=2.0)
            if cls._proc.stdout:
                cls._proc.stdout.close()
            if cls._proc.stderr:
                cls._proc.stderr.close()
        if hasattr(cls, "_tmpdir"):
            cls._tmpdir.cleanup()

    def _req(
        self,
        method: str,
        path: str,
        body: dict | None = None,
        extra_headers: dict[str, str] | None = None,
    ) -> tuple[int, dict]:
        conn = http.client.HTTPConnection("127.0.0.1", self._port, timeout=5.0)
        headers = {"Host": f"127.0.0.1:{self._port}"}
        payload = None
        if body is not None:
            payload = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        if extra_headers:
            headers.update(extra_headers)
        conn.request(method, path, body=payload, headers=headers)
        resp = conn.getresponse()
        raw = resp.read().decode("utf-8", errors="replace")
        conn.close()
        try:
            parsed = json.loads(raw) if raw.strip() else {}
        except json.JSONDecodeError:
            parsed = {"raw": raw}
        return resp.status, parsed

    def test_01_health_and_system_manifest(self) -> None:
        code, health = self._req("GET", "/api/v1/health")
        self.assertEqual(code, 200)
        self.assertEqual(health.get("version"), "0.1.0-alpha.90")
        self.assertEqual(health.get("cpp20_modules"), 35)

        code, manifest = self._req("GET", "/api/v1/system/manifest")
        self.assertEqual(code, 200)
        self.assertEqual(manifest.get("version"), "0.1.0-alpha.90")

    def test_02_profile_lifecycle_and_audit_chain(self) -> None:
        code, created = self._req(
            "POST",
            "/api/v1/profiles",
            {"name": "M3 QA Live Profile", "engine": "chromium", "os_family": "linux"},
        )
        self.assertIn(code, (200, 201), f"Create profile failed: {code} {created}")
        pid = created.get("id") or created.get("profile", {}).get("id")
        self.assertTrue(pid, f"Missing profile id: {created}")

        code, listed = self._req("GET", "/api/v1/profiles")
        self.assertEqual(code, 200)
        self.assertIn(pid, json.dumps(listed))

        code, deleted = self._req("DELETE", f"/api/v1/profiles/{pid}")
        self.assertIn(code, (200, 204), f"Delete profile failed: {code} {deleted}")

        code, listed_after = self._req("GET", "/api/v1/profiles")
        self.assertEqual(code, 200)
        self.assertNotIn(pid, json.dumps(listed_after))

        code, verify = self._req("GET", "/api/v1/audit-logs/verify")
        self.assertEqual(code, 200)
        self.assertTrue(verify.get("valid", verify.get("chain_valid", False)))

    def test_03_vault_crypto_roundtrip_and_diagnostics(self) -> None:
        code, status = self._req("GET", "/api/v1/vault/status")
        self.assertEqual(code, 200)
        self.assertTrue(status)

        code, zk = self._req("GET", "/api/v1/vault/zero-knowledge-audit")
        self.assertEqual(code, 200)
        self.assertTrue(zk)

        code, enc = self._req(
            "POST",
            "/api/v1/vault/encrypt",
            {"plaintext": "prism-m3-secret", "passphrase": "m3-qa-passphrase"},
        )
        self.assertEqual(code, 200, f"Encrypt failed: {code} {enc}")
        self.assertIn("ciphertext_hex", enc)

        code, dec = self._req(
            "POST",
            "/api/v1/vault/decrypt",
            {
                "salt_hex": enc["salt_hex"],
                "iv_hex": enc["iv_hex"],
                "tag_hex": enc["tag_hex"],
                "ciphertext_hex": enc["ciphertext_hex"],
                "passphrase": "m3-qa-passphrase",
            },
        )
        self.assertEqual(code, 200, f"Decrypt failed: {code} {dec}")
        self.assertEqual(dec.get("plaintext"), "prism-m3-secret")

        # Wrong passphrase must fail cleanly
        code, bad_dec = self._req(
            "POST",
            "/api/v1/vault/decrypt",
            {
                "salt_hex": enc["salt_hex"],
                "iv_hex": enc["iv_hex"],
                "tag_hex": enc["tag_hex"],
                "ciphertext_hex": enc["ciphertext_hex"],
                "passphrase": "wrong-passphrase",
            },
        )
        self.assertGreaterEqual(code, 400, f"Wrong passphrase should fail: {code} {bad_dec}")

    def test_04_relays_snapshots_and_security_barriers(self) -> None:
        for ep in (
            "/api/v1/relays/pool-diagnostics",
            "/api/v1/relays/circuit-isolation",
            "/api/v1/snapshots/summary",
        ):
            code, data = self._req("GET", ep)
            self.assertEqual(code, 200, f"{ep} failed: {code} {data}")

        # Anti-DNS-rebinding check (403)
        code, _ = self._req("GET", "/api/v1/health", extra_headers={"Host": "evil.attacker.example"})
        self.assertEqual(code, 403)

        # Anti-CSRF check (403)
        code, _ = self._req("GET", "/api/v1/health", extra_headers={"Sec-Fetch-Site": "cross-site"})
        self.assertEqual(code, 403)

        # Unknown route (404)
        code, _ = self._req("GET", "/api/v1/does-not-exist-m3")
        self.assertEqual(code, 404)


if __name__ == "__main__":
    unittest.main()
