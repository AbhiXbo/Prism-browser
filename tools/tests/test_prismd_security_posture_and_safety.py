# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Security Posture & Safety Diagnostics Tests."""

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


class TestPrismdSecurityPostureAndSafety(unittest.TestCase):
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

    def test_01_security_posture(self) -> None:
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
                    st_posture, posture, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/security/posture",
                    )
                    self.assertEqual(
                        st_posture,
                        200,
                        f"Unexpected GET /api/v1/security/posture response: {posture}",
                    )
                    self.assertIsInstance(posture, dict)

                    score = self._assert_non_bool_int(
                        posture.get("score"),
                        "score",
                        posture,
                    )
                    self.assertEqual(
                        score,
                        100,
                        f"Expected score == 100: {posture}",
                    )

                    self.assertEqual(
                        posture.get("grade"),
                        "A",
                        f"Expected grade == 'A': {posture}",
                    )

                    self.assertIs(
                        posture.get("loopback_only"),
                        True,
                        f"Expected loopback_only is True: {posture}",
                    )
                    self.assertIs(
                        posture.get("anti_dns_rebinding"),
                        True,
                        f"Expected anti_dns_rebinding is True: {posture}",
                    )
                    self.assertIs(
                        posture.get("anti_csrf"),
                        True,
                        f"Expected anti_csrf is True: {posture}",
                    )
                    self.assertIs(
                        posture.get("audit_chain_valid"),
                        True,
                        f"Expected audit_chain_valid is True: {posture}",
                    )
                    self.assertIs(
                        posture.get("vault_encrypted"),
                        True,
                        f"Expected vault_encrypted is True: {posture}",
                    )

                    orphaned_relays = self._assert_non_bool_int(
                        posture.get("orphaned_relays"),
                        "orphaned_relays",
                        posture,
                    )
                    self.assertEqual(
                        orphaned_relays,
                        0,
                        f"Expected orphaned_relays == 0: {posture}",
                    )

                    controls = posture.get("controls")
                    self.assertIsInstance(
                        controls,
                        list,
                        f"controls must be list: {posture}",
                    )
                    self.assertEqual(
                        len(controls),
                        5,
                        f"Expected len(controls) == 5: {posture}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_diagnostics_safety(self) -> None:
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
                    # 1. Create 1 profile + 1 snapshot
                    pid = self._create_profile(
                        conn,
                        "Safety-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    self._create_snapshot(conn, pid, "safety-snap-1")

                    # 2. Query GET /api/v1/diagnostics/safety
                    st_safety, safety, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/diagnostics/safety",
                    )
                    self.assertEqual(
                        st_safety,
                        200,
                        f"Unexpected GET /api/v1/diagnostics/safety response: {safety}",
                    )
                    self.assertIsInstance(safety, dict)

                    self.assertEqual(
                        safety.get("status"),
                        "ok",
                        f"Expected status == 'ok': {safety}",
                    )
                    self.assertEqual(
                        safety.get("cpp_standard"),
                        "C++20",
                        f"Expected cpp_standard == 'C++20': {safety}",
                    )

                    self.assertIs(
                        safety.get("raii_enforced"),
                        True,
                        f"Expected raii_enforced is True: {safety}",
                    )
                    self.assertIs(
                        safety.get("werror_clean"),
                        True,
                        f"Expected werror_clean is True: {safety}",
                    )
                    self.assertIs(
                        safety.get("bounded_limits_ok"),
                        True,
                        f"Expected bounded_limits_ok is True: {safety}",
                    )

                    active_profiles = self._assert_non_bool_int(
                        safety.get("active_profiles"),
                        "active_profiles",
                        safety,
                    )
                    self.assertEqual(
                        active_profiles,
                        1,
                        f"Expected active_profiles == 1: {safety}",
                    )

                    total_snapshots = self._assert_non_bool_int(
                        safety.get("total_snapshots"),
                        "total_snapshots",
                        safety,
                    )
                    self.assertEqual(
                        total_snapshots,
                        1,
                        f"Expected total_snapshots == 1: {safety}",
                    )

                    invariants = safety.get("invariants")
                    self.assertIsInstance(
                        invariants,
                        list,
                        f"invariants must be list: {safety}",
                    )
                    self.assertEqual(
                        len(invariants),
                        4,
                        f"Expected len(invariants) == 4: {safety}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_posture_and_safety_endpoints(self) -> None:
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
                    "/api/v1/security/posture",
                    "/api/v1/diagnostics/safety",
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
