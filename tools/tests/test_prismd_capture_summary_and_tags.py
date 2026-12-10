# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Capture Summary & Profile Tag/Group Filter Tests."""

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


class TestPrismdCaptureSummaryAndTags(unittest.TestCase):
    def test_01_captures_summary_endpoint(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        win_capture_id = "win11-rtx4070-summary-01"
        win_capture = {
            "capture_id": win_capture_id,
            "os_family": "windows",
            "gpu_renderer": "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)",
            "user_agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/136.0.0.0 Safari/537.36",
            "timezone": "America/New_York",
            "locale": "en-US",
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
                    # 1. Import a valid Windows capture
                    st_imp, res_imp = _request_json(
                        conn,
                        "POST",
                        "/api/v1/captures/import",
                        win_capture,
                    )
                    self.assertEqual(
                        st_imp,
                        201,
                        f"Windows capture import failed: {res_imp}",
                    )
                    self.assertTrue(res_imp.get("imported"), f"Expected imported=True: {res_imp}")
                    self.assertEqual(res_imp.get("capture_id"), win_capture_id)

                    # 2. Fetch capture summary -> 200, total_captures == 1, by_os_family["windows"] == 1, unique_gpu_renderers == 1
                    st_sum, summary = _request_json(conn, "GET", "/api/v1/captures/summary")
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/captures/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_captures = summary.get("total_captures")
                    self.assertIsInstance(
                        total_captures,
                        int,
                        f"total_captures must be int: {summary}",
                    )
                    self.assertNotIsInstance(
                        total_captures,
                        bool,
                        f"total_captures must not be bool: {summary}",
                    )
                    self.assertEqual(
                        total_captures,
                        1,
                        f"Expected total_captures == 1: {summary}",
                    )

                    by_os_family = summary.get("by_os_family")
                    self.assertIsInstance(
                        by_os_family,
                        dict,
                        f"by_os_family must be dict: {summary}",
                    )
                    win_count = by_os_family.get("windows")
                    self.assertIsInstance(
                        win_count,
                        int,
                        f"by_os_family['windows'] must be int: {summary}",
                    )
                    self.assertNotIsInstance(
                        win_count,
                        bool,
                        f"by_os_family['windows'] must not be bool: {summary}",
                    )
                    self.assertEqual(
                        win_count,
                        1,
                        f"Expected by_os_family['windows'] == 1: {summary}",
                    )

                    unique_gpu_renderers = summary.get("unique_gpu_renderers")
                    self.assertIsInstance(
                        unique_gpu_renderers,
                        int,
                        f"unique_gpu_renderers must be int: {summary}",
                    )
                    self.assertNotIsInstance(
                        unique_gpu_renderers,
                        bool,
                        f"unique_gpu_renderers must not be bool: {summary}",
                    )
                    self.assertEqual(
                        unique_gpu_renderers,
                        1,
                        f"Expected unique_gpu_renderers == 1: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_profiles_by_tag_and_group(self) -> None:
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
                    # 1. Create a profile
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "OpsTeam-QA-Profile",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_create,
                        201,
                        f"Profile creation failed: {prof}",
                    )
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Set profile metadata
                    q_pid = quote(pid, safe="")
                    st_meta, meta_res = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{q_pid}/meta",
                        {
                            "group_name": "OpsTeam",
                            "tags_csv": "work,qa",
                            "notes": "verified",
                        },
                    )
                    self.assertEqual(
                        st_meta,
                        200,
                        f"Unexpected POST /api/v1/profiles/{pid}/meta response: {meta_res}",
                    )

                    # 3. Query profiles by tag -> 200, count == 1
                    st_tag, tag_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/by-tag?tag=work",
                    )
                    self.assertEqual(
                        st_tag,
                        200,
                        f"Unexpected GET /api/v1/profiles/by-tag?tag=work response: {tag_res}",
                    )
                    self.assertIsInstance(tag_res, dict)
                    tag_count = tag_res.get("count")
                    self.assertIsInstance(
                        tag_count,
                        int,
                        f"by-tag count must be int: {tag_res}",
                    )
                    self.assertNotIsInstance(
                        tag_count,
                        bool,
                        f"by-tag count must not be bool: {tag_res}",
                    )
                    self.assertEqual(
                        tag_count,
                        1,
                        f"Expected by-tag count == 1: {tag_res}",
                    )

                    # 4. Query profiles by group -> 200, count == 1
                    st_group, group_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/by-group?group=OpsTeam",
                    )
                    self.assertEqual(
                        st_group,
                        200,
                        f"Unexpected GET /api/v1/profiles/by-group?group=OpsTeam response: {group_res}",
                    )
                    self.assertIsInstance(group_res, dict)
                    group_count = group_res.get("count")
                    self.assertIsInstance(
                        group_count,
                        int,
                        f"by-group count must be int: {group_res}",
                    )
                    self.assertNotIsInstance(
                        group_count,
                        bool,
                        f"by-group count must not be bool: {group_res}",
                    )
                    self.assertEqual(
                        group_count,
                        1,
                        f"Expected by-group count == 1: {group_res}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
