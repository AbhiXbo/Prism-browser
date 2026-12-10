# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser v0.1.0-alpha.15 — Live prismd Captures Filter/Lookup & Audit Summary Tests."""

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


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
) -> tuple[int, dict]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    raw = resp.read().decode("utf-8")
    data = json.loads(raw) if raw else {}
    return resp.status, data


class TestPrismdCapturesAndAuditSummary(unittest.TestCase):
    def test_01_captures_os_filter_lookup_and_not_found(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        win_capture_id = "win11-rtx4070-cap-01"
        win_capture = {
            "capture_id": win_capture_id,
            "os_family": "windows",
            "gpu_renderer": "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)",
            "user_agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36",
            "timezone": "America/New_York",
            "locale": "en-US",
        }
        linux_capture = {
            "capture_id": "linux-mesa-cap-01",
            "os_family": "linux",
            "gpu_renderer": "ANGLE (AMD, AMD Radeon RX 6600 (radeonsi, navi23, LLVM 15.0.6, DRM 3.49, 6.1.0-28-amd64), OpenGL 4.6 Mesa 22.3.6)",
            "user_agent": "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36",
            "timezone": "Europe/Paris",
            "locale": "fr-FR",
        }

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
                    # 1. Import a valid Windows capture and a Linux capture to verify OS filtering
                    st_win, res_win = _request_json(conn, "POST", "/api/v1/captures/import", win_capture)
                    self.assertEqual(st_win, 201, f"Windows capture import failed: {res_win}")
                    self.assertTrue(res_win.get("imported"))
                    self.assertEqual(res_win.get("capture_id"), win_capture_id)

                    st_lin, res_lin = _request_json(conn, "POST", "/api/v1/captures/import", linux_capture)
                    self.assertEqual(st_lin, 201, f"Linux capture import failed: {res_lin}")

                    # 2. Filtered listing: GET /api/v1/captures?os=windows -> 200, count == 1
                    st_list, data = _request_json(conn, "GET", "/api/v1/captures?os=windows")
                    self.assertEqual(
                        st_list,
                        200,
                        f"Unexpected GET /api/v1/captures?os=windows response: {data}",
                    )
                    self.assertIsInstance(data, dict)
                    self.assertEqual(data.get("count"), 1)
                    captures = data.get("captures")
                    self.assertIsInstance(captures, list)
                    self.assertEqual(len(captures), 1)
                    self.assertEqual(captures[0].get("capture_id"), win_capture_id)
                    self.assertEqual(captures[0].get("os_family"), "windows")

                    # 3. Single capture lookup: GET /api/v1/captures/<id> -> 200
                    encoded_id = quote(win_capture_id, safe="")
                    st_one, detail = _request_json(conn, "GET", f"/api/v1/captures/{encoded_id}")
                    self.assertEqual(
                        st_one,
                        200,
                        f"Unexpected GET /api/v1/captures/{win_capture_id} response: {detail}",
                    )
                    self.assertIsInstance(detail, dict)
                    capture_obj = detail.get("capture", detail)
                    self.assertIsInstance(capture_obj, dict)
                    self.assertEqual(capture_obj.get("capture_id"), win_capture_id)
                    self.assertEqual(capture_obj.get("os_family"), "windows")

                    # 4. Missing capture lookup: GET /api/v1/captures/missing-id -> 404
                    st_404, missing = _request_json(conn, "GET", "/api/v1/captures/missing-id")
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for missing capture id, got {st_404}: {missing}",
                    )
                    self.assertIsInstance(missing, dict)
                    self.assertIn("error", missing)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_audit_logs_summary_after_profile_creation(self) -> None:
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
                    # 1. Create a profile so at least one audit ledger entry is recorded
                    st_prof, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "AuditSummary-Win11",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    self.assertTrue(str(prof.get("id", "")).startswith("prof-"))

                    # 2. Fetch audit summary: GET /api/v1/audit-logs/summary -> 200
                    st_sum, summary = _request_json(conn, "GET", "/api/v1/audit-logs/summary")
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)
                    self.assertIs(summary.get("chain_valid"), True)

                    total_entries = summary.get("total_entries")
                    self.assertIsInstance(total_entries, int)
                    self.assertGreaterEqual(total_entries, 1)

                    latest_hash = summary.get("latest_hash")
                    self.assertIsInstance(latest_hash, str)
                    self.assertEqual(len(latest_hash), 64)
                    self.assertTrue(
                        all(ch in "0123456789abcdefABCDEF" for ch in latest_hash),
                        f"latest_hash is not valid hex: {latest_hash!r}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
