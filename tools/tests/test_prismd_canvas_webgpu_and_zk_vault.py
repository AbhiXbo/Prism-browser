# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Canvas/WebGPU Coherence & Zero-Knowledge Vault Audit Tests."""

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


class TestPrismdCanvasWebgpuAndZkVault(unittest.TestCase):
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
            bool(sid),
            f"Missing snapshot_id for '{label}' on '{profile_id}': {snap}",
        )
        return sid

    def _assert_canvas_webgpu_coherence_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertIs(
            payload.get("color_space_anchored"),
            True,
            f"Expected color_space_anchored == True: {payload}",
        )
        self.assertIs(
            payload.get("png_filter_deterministic"),
            True,
            f"Expected png_filter_deterministic == True: {payload}",
        )
        self.assertIs(
            payload.get("webgpu_timestamp_coarsened"),
            True,
            f"Expected webgpu_timestamp_coarsened == True: {payload}",
        )
        bucket_us = self._assert_non_bool_int(
            payload.get("webgpu_timestamp_bucket_us"),
            "webgpu_timestamp_bucket_us",
            payload,
        )
        self.assertEqual(
            bucket_us,
            100,
            f"Expected webgpu_timestamp_bucket_us == 100: {payload}",
        )
        self.assertIs(
            payload.get("preferred_canvas_format_anchored"),
            True,
            f"Expected preferred_canvas_format_anchored == True: {payload}",
        )

    def _assert_zero_knowledge_audit_invariants(self, payload: dict) -> None:
        self.assertIsInstance(payload, dict)
        self.assertEqual(
            payload.get("cipher"),
            "AES-256-GCM",
            f"Expected cipher == 'AES-256-GCM': {payload}",
        )
        self.assertEqual(
            payload.get("kdf"),
            "HKDF-SHA256+PBKDF2",
            f"Expected kdf == 'HKDF-SHA256+PBKDF2': {payload}",
        )
        self.assertIs(
            payload.get("zero_plaintext_at_rest"),
            True,
            f"Expected zero_plaintext_at_rest == True: {payload}",
        )
        self.assertIs(
            payload.get("local_key_custody_only"),
            True,
            f"Expected local_key_custody_only == True: {payload}",
        )
        self.assertIs(
            payload.get("aead_tag_verified"),
            True,
            f"Expected aead_tag_verified == True: {payload}",
        )

    def test_01_canvas_webgpu_coherence(self) -> None:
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
                        # 1. Query GET /api/v1/engine/canvas-webgpu-coherence on an empty fleet
                        st_empty, empty_coherence, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/engine/canvas-webgpu-coherence",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/engine/canvas-webgpu-coherence response: {empty_coherence}",
                        )
                        self._assert_canvas_webgpu_coherence_invariants(empty_coherence)

                        empty_total = self._assert_non_bool_int(
                            empty_coherence.get("total_profiles"),
                            "total_profiles",
                            empty_coherence,
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_coherence}",
                        )
                        empty_coherent = self._assert_non_bool_int(
                            empty_coherence.get("coherent_profiles"),
                            "coherent_profiles",
                            empty_coherence,
                        )
                        self.assertEqual(
                            empty_coherent,
                            0,
                            f"Expected coherent_profiles == 0 on empty fleet: {empty_coherence}",
                        )
                        empty_pct = self._assert_non_bool_number(
                            empty_coherence.get("coherence_coverage_pct"),
                            "coherence_coverage_pct",
                            empty_coherence,
                        )
                        self.assertGreaterEqual(
                            empty_pct,
                            0.0,
                            f"Expected coherence_coverage_pct >= 0.0: {empty_coherence}",
                        )
                        self.assertLessEqual(
                            empty_pct,
                            100.0,
                            f"Expected coherence_coverage_pct <= 100.0: {empty_coherence}",
                        )

                        # 2. Create a profile and re-verify Canvas/WebGPU coherence
                        self._create_profile(
                            conn,
                            "CanvasWebGpuCoherence-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, after_coherence, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/engine/canvas-webgpu-coherence",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/engine/canvas-webgpu-coherence response: {after_coherence}",
                        )
                        self._assert_canvas_webgpu_coherence_invariants(after_coherence)

                        after_total = self._assert_non_bool_int(
                            after_coherence.get("total_profiles"),
                            "total_profiles",
                            after_coherence,
                        )
                        self.assertEqual(
                            after_total,
                            1,
                            f"Expected total_profiles == 1 after creating profile: {after_coherence}",
                        )
                        after_coherent = self._assert_non_bool_int(
                            after_coherence.get("coherent_profiles"),
                            "coherent_profiles",
                            after_coherence,
                        )
                        self.assertGreaterEqual(
                            after_coherent,
                            0,
                            f"Expected coherent_profiles >= 0: {after_coherence}",
                        )
                        self.assertLessEqual(
                            after_coherent,
                            after_total,
                            f"Expected coherent_profiles <= total_profiles: {after_coherence}",
                        )
                        after_pct = self._assert_non_bool_number(
                            after_coherence.get("coherence_coverage_pct"),
                            "coherence_coverage_pct",
                            after_coherence,
                        )
                        self.assertGreaterEqual(
                            after_pct,
                            0.0,
                            f"Expected coherence_coverage_pct >= 0.0: {after_coherence}",
                        )
                        self.assertLessEqual(
                            after_pct,
                            100.0,
                            f"Expected coherence_coverage_pct <= 100.0: {after_coherence}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_zero_knowledge_audit(self) -> None:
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
                        # 1. Query GET /api/v1/vault/zero-knowledge-audit on an empty fleet
                        st_empty, empty_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/vault/zero-knowledge-audit",
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET /api/v1/vault/zero-knowledge-audit response: {empty_audit}",
                        )
                        self._assert_zero_knowledge_audit_invariants(empty_audit)

                        empty_profiles = self._assert_non_bool_int(
                            empty_audit.get("audited_profiles"),
                            "audited_profiles",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_profiles,
                            0,
                            f"Expected audited_profiles == 0 on empty fleet: {empty_audit}",
                        )
                        empty_snapshots = self._assert_non_bool_int(
                            empty_audit.get("audited_snapshots"),
                            "audited_snapshots",
                            empty_audit,
                        )
                        self.assertEqual(
                            empty_snapshots,
                            0,
                            f"Expected audited_snapshots == 0 on empty fleet: {empty_audit}",
                        )
                        empty_score = self._assert_non_bool_number(
                            empty_audit.get("compliance_score_pct"),
                            "compliance_score_pct",
                            empty_audit,
                        )
                        self.assertGreaterEqual(
                            empty_score,
                            0.0,
                            f"Expected compliance_score_pct >= 0.0: {empty_audit}",
                        )
                        self.assertLessEqual(
                            empty_score,
                            100.0,
                            f"Expected compliance_score_pct <= 100.0: {empty_audit}",
                        )

                        # 2. Create a profile and snapshot, then re-verify zero-knowledge vault audit
                        pid = self._create_profile(
                            conn,
                            "ZeroKnowledgeAudit-Win11-1",
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )
                        self._create_snapshot(conn, pid, "zk-audit-snap-1")

                        st_after, after_audit, _ = _request_json(
                            conn,
                            "GET",
                            "/api/v1/vault/zero-knowledge-audit",
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET /api/v1/vault/zero-knowledge-audit response: {after_audit}",
                        )
                        self._assert_zero_knowledge_audit_invariants(after_audit)

                        after_profiles = self._assert_non_bool_int(
                            after_audit.get("audited_profiles"),
                            "audited_profiles",
                            after_audit,
                        )
                        self.assertEqual(
                            after_profiles,
                            1,
                            f"Expected audited_profiles == 1 after creating profile: {after_audit}",
                        )
                        after_snapshots = self._assert_non_bool_int(
                            after_audit.get("audited_snapshots"),
                            "audited_snapshots",
                            after_audit,
                        )
                        self.assertEqual(
                            after_snapshots,
                            1,
                            f"Expected audited_snapshots == 1 after creating snapshot: {after_audit}",
                        )
                        after_score = self._assert_non_bool_number(
                            after_audit.get("compliance_score_pct"),
                            "compliance_score_pct",
                            after_audit,
                        )
                        self.assertGreaterEqual(
                            after_score,
                            0.0,
                            f"Expected compliance_score_pct >= 0.0: {after_audit}",
                        )
                        self.assertLessEqual(
                            after_score,
                            100.0,
                            f"Expected compliance_score_pct <= 100.0: {after_audit}",
                        )
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_security_guards_on_canvas_webgpu_and_zk_vault_endpoints(self) -> None:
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
                        "/api/v1/engine/canvas-webgpu-coherence",
                        "/api/v1/vault/zero-knowledge-audit",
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
