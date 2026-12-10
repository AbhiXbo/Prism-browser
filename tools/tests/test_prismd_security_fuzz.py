# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0

"""Security boundary & fuzz regression tests for native C++20 `daemon/prismd`."""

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


def _flip_hex_bit(hex_str: str, byte_index: int = 0, mask: int = 0x01) -> str:
    raw = bytearray(bytes.fromhex(hex_str))
    raw[byte_index] ^= mask
    return raw.hex()


class TestPrismdSecurityFuzz(unittest.TestCase):
    """Live security-boundary fuzz tests against `daemon/prismd`."""

    _tmp_dir: tempfile.TemporaryDirectory[str]
    _port: int
    _proc: subprocess.Popen[str]

    @classmethod
    def setUpClass(cls) -> None:
        if not PRISMD.is_file():
            raise RuntimeError(f"daemon/prismd binary missing at {PRISMD}")
        cls._tmp_dir = tempfile.TemporaryDirectory(dir=str(ROOT))
        cls._port = _free_port()
        cls._proc = subprocess.Popen(
            [
                str(PRISMD),
                "--host",
                "127.0.0.1",
                "--port",
                str(cls._port),
                "--data-dir",
                cls._tmp_dir.name,
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            _wait_ready(cls._port)
        except Exception:
            cls._proc.terminate()
            cls._proc.wait(timeout=5)
            cls._tmp_dir.cleanup()
            raise

    @classmethod
    def tearDownClass(cls) -> None:
        if cls._proc.poll() is None:
            cls._proc.terminate()
            try:
                cls._proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                cls._proc.kill()
                cls._proc.wait(timeout=5)
        if cls._proc.stdout:
            cls._proc.stdout.close()
        if cls._proc.stderr:
            cls._proc.stderr.close()
        cls._tmp_dir.cleanup()

    def _request(
        self,
        method: str,
        path: str,
        body: bytes | str | None = None,
        headers: dict[str, str] | None = None,
    ) -> tuple[int, bytes]:
        conn = http.client.HTTPConnection("127.0.0.1", self._port, timeout=5)
        try:
            hdrs = dict(headers or {})
            payload: bytes | None
            if isinstance(body, str):
                payload = body.encode("utf-8")
            else:
                payload = body
            conn.request(method, path, body=payload, headers=hdrs)
            resp = conn.getresponse()
            data = resp.read()
            return resp.status, data
        finally:
            conn.close()

    def _assert_healthy(self) -> None:
        self.assertIsNone(self._proc.poll(), "prismd process exited unexpectedly")
        status, data = self._request("GET", "/api/v1/health")
        self.assertEqual(status, 200, f"Expected 200 from /api/v1/health, got {status}: {data!r}")
        body = json.loads(data.decode("utf-8"))
        self.assertEqual(body.get("status"), "ok")
        self.assertEqual(body.get("daemon"), "prismd-cpp20")

    def test_01_dns_rebinding_host_header_fuzz_matrix(self) -> None:
        """All non-loopback Host headers must be blocked with 403 Forbidden."""
        malicious_hosts = (
            "attacker.com",
            "127.0.0.1.evil.com",
            "localhost.evil.org",
            "attacker.com:8080",
            "127.0.0.1.evil.com:443",
            "LOCALHOST.EVIL.ORG",
            "evil-localhost",
            "127.0.0.2",
        )
        for host in malicious_hosts:
            with self.subTest(host=host):
                status, data = self._request("GET", "/api/v1/health", headers={"Host": host})
                self.assertEqual(status, 403, f"Host={host!r} returned {status}: {data!r}")
                payload = json.loads(data.decode("utf-8"))
                self.assertIn("error", payload)
        self._assert_healthy()

    def test_02_cross_site_csrf_sec_fetch_site_blocked(self) -> None:
        """Cross-site Sec-Fetch-Site headers must be rejected with 403 on GET and POST."""
        cases = (
            ("GET", "/api/v1/health", None, "cross-site"),
            ("GET", "/api/v1/profiles", None, "Cross-Site"),
            (
                "POST",
                "/api/v1/profiles",
                json.dumps({"name": "csrf-probe", "anchor_id": "linux-desktop", "engine_flavor": "chromium"}),
                "cross-site",
            ),
            (
                "POST",
                "/api/v1/vault/encrypt",
                json.dumps({"plaintext": "secret", "passphrase": "pw"}),
                "CROSS-SITE",
            ),
        )
        for method, path, body, sec_fetch in cases:
            with self.subTest(method=method, path=path, sec_fetch_site=sec_fetch):
                headers = {"Sec-Fetch-Site": sec_fetch}
                if body is not None:
                    headers["Content-Type"] = "application/json"
                status, data = self._request(method, path, body=body, headers=headers)
                self.assertEqual(status, 403, f"{method} {path} with Sec-Fetch-Site={sec_fetch!r} returned {status}")
                payload = json.loads(data.decode("utf-8"))
                self.assertIn("error", payload)
        self._assert_healthy()

    def test_03_path_traversal_capture_id_injection_rejected(self) -> None:
        """Path-traversal and separator capture_id payloads must be rejected with 422."""
        traversal_ids = (
            "../../etc/passwd",
            "../escape",
            "a/b",
            "..\\escape",
            "valid/../../escape",
            "..",
            "",
        )
        for capture_id in traversal_ids:
            with self.subTest(capture_id=capture_id):
                body = json.dumps({
                    "capture_id": capture_id,
                    "os_family": "linux",
                    "gpu_renderer": "ANGLE (Mesa, llvmpipe (LLVM 17.0.6, 256 bits), OpenGL 4.5)",
                    "user_agent": "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36",
                    "timezone": "UTC",
                    "locale": "en-US",
                })
                status, data = self._request(
                    "POST",
                    "/api/v1/captures/import",
                    body=body,
                    headers={"Content-Type": "application/json"},
                )
                self.assertEqual(status, 422, f"capture_id={capture_id!r} returned {status}: {data!r}")
                payload = json.loads(data.decode("utf-8"))
                self.assertIn("error", payload)

        # Verify no captures were written and daemon remains healthy
        st_list, list_data = self._request("GET", "/api/v1/captures")
        self.assertEqual(st_list, 200)
        self.assertEqual(json.loads(list_data.decode("utf-8"))["count"], 0)
        self._assert_healthy()

    def test_04_malformed_and_empty_json_payloads_do_not_crash_prismd(self) -> None:
        """Malformed/empty payloads on sensitive POST endpoints return clean 400/422 and keep prismd alive."""
        endpoints = (
            "/api/v1/vault/encrypt",
            "/api/v1/proxies/start",
            "/api/v1/engines/register",
        )
        malformed_payloads: tuple[bytes | str, ...] = (
            b"",
            "{}",
            "{",
            "not-valid-json",
            "[]",
            '{"unterminated": "value',
            b"\x00\x01\x02\xff\xfe",
            '{"plaintext": "", "passphrase": ""}',
        )
        for endpoint in endpoints:
            for payload in malformed_payloads:
                with self.subTest(endpoint=endpoint, payload=payload):
                    status, data = self._request(
                        "POST",
                        endpoint,
                        body=payload,
                        headers={"Content-Type": "application/json"},
                    )
                    self.assertIn(
                        status,
                        (400, 422),
                        f"POST {endpoint} with {payload!r} returned {status}: {data!r}",
                    )
                    parsed = json.loads(data.decode("utf-8"))
                    self.assertIn("error", parsed)

        # Also verify non-existent binary path on /api/v1/engines/register returns clean 422
        status, data = self._request(
            "POST",
            "/api/v1/engines/register",
            body=json.dumps({
                "engine": "chromium",
                "version": "M159-missing",
                "binary_path": "/nonexistent/prism/engine/binary",
            }),
            headers={"Content-Type": "application/json"},
        )
        self.assertEqual(status, 422, f"Missing binary returned {status}: {data!r}")

        self._assert_healthy()

    def test_05_aes256gcm_ciphertext_bitflip_tamper_returns_401(self) -> None:
        """Bit-flipping AES-256-GCM ciphertext, tag, or IV must fail authentication with 401."""
        plaintext = "prism-session-secret-payload-9876543210"
        passphrase = "vault-security-fuzz-passphrase"

        st_enc, enc_data = self._request(
            "POST",
            "/api/v1/vault/encrypt",
            body=json.dumps({"plaintext": plaintext, "passphrase": passphrase}),
            headers={"Content-Type": "application/json"},
        )
        self.assertEqual(st_enc, 200, f"Encrypt failed: {st_enc} {enc_data!r}")
        envelope = json.loads(enc_data.decode("utf-8"))
        self.assertEqual(envelope["alg"], "AES-256-GCM")

        # Sanity check: untampered envelope decrypts cleanly
        valid_req = dict(envelope)
        valid_req["passphrase"] = passphrase
        st_ok, ok_data = self._request(
            "POST",
            "/api/v1/vault/decrypt",
            body=json.dumps(valid_req),
            headers={"Content-Type": "application/json"},
        )
        self.assertEqual(st_ok, 200)
        self.assertEqual(json.loads(ok_data.decode("utf-8"))["plaintext"], plaintext)

        # Tamper matrix: bit-flip in ciphertext (first & last byte), GCM tag, and IV
        ct_len = len(bytes.fromhex(envelope["ciphertext_hex"]))
        tamper_cases = (
            ("ciphertext_first_bit", "ciphertext_hex", 0, 0x01),
            ("ciphertext_last_bit", "ciphertext_hex", ct_len - 1, 0x80),
            ("gcm_tag_bit", "tag_hex", 0, 0x01),
            ("gcm_iv_bit", "iv_hex", 0, 0x01),
        )
        for label, field, byte_idx, mask in tamper_cases:
            with self.subTest(tamper=label):
                tampered = dict(envelope)
                tampered["passphrase"] = passphrase
                tampered[field] = _flip_hex_bit(envelope[field], byte_idx, mask)
                st_tamper, tamper_data = self._request(
                    "POST",
                    "/api/v1/vault/decrypt",
                    body=json.dumps(tampered),
                    headers={"Content-Type": "application/json"},
                )
                self.assertEqual(
                    st_tamper,
                    401,
                    f"Tamper case {label} returned {st_tamper}: {tamper_data!r}",
                )
                self.assertIn("error", json.loads(tamper_data.decode("utf-8")))

        self._assert_healthy()


if __name__ == "__main__":
    unittest.main(verbosity=2)
