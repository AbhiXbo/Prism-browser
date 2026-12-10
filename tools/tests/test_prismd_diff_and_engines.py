# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Diff & Engines Summary Tests."""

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


class TestPrismdDiffAndEngines(unittest.TestCase):
    def test_01_profile_diff_endpoint(self) -> None:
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
                    # 1. Create two profiles (one chromium, one gecko)
                    st_p1, prof1 = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Diff-Chromium",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_p1, 201, f"Chromium profile creation failed: {prof1}")
                    pid1 = str(prof1.get("id", ""))
                    self.assertTrue(
                        pid1.startswith("prof-"),
                        f"Unexpected profile id 1: {prof1}",
                    )

                    st_p2, prof2 = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Diff-Gecko",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "gecko",
                        },
                    )
                    self.assertEqual(st_p2, 201, f"Gecko profile creation failed: {prof2}")
                    pid2 = str(prof2.get("id", ""))
                    self.assertTrue(
                        pid2.startswith("prof-"),
                        f"Unexpected profile id 2: {prof2}",
                    )

                    q_pid1 = quote(pid1, safe="")
                    q_pid2 = quote(pid2, safe="")

                    # 2. Diff two distinct profiles -> 200, identical is False, "engine_flavor" in changed_fields
                    st_diff, diff_ab = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/diff?a={q_pid1}&b={q_pid2}",
                    )
                    self.assertEqual(
                        st_diff,
                        200,
                        f"Unexpected GET /api/v1/profiles/diff?a={pid1}&b={pid2} response: {diff_ab}",
                    )
                    self.assertIsInstance(diff_ab, dict)
                    self.assertIs(
                        diff_ab.get("identical"),
                        False,
                        f"Expected identical is False: {diff_ab}",
                    )
                    changed_fields = diff_ab.get("changed_fields")
                    self.assertIsInstance(
                        changed_fields,
                        list,
                        f"changed_fields must be list: {diff_ab}",
                    )
                    self.assertIn(
                        "engine_flavor",
                        changed_fields,
                        f"Expected 'engine_flavor' in changed_fields: {diff_ab}",
                    )

                    # 3. Diff profile against itself -> 200, identical is True, changed_fields == []
                    st_same, diff_aa = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/diff?a={q_pid1}&b={q_pid1}",
                    )
                    self.assertEqual(
                        st_same,
                        200,
                        f"Unexpected GET /api/v1/profiles/diff?a={pid1}&b={pid1} response: {diff_aa}",
                    )
                    self.assertIsInstance(diff_aa, dict)
                    self.assertIs(
                        diff_aa.get("identical"),
                        True,
                        f"Expected identical is True: {diff_aa}",
                    )
                    self.assertEqual(
                        diff_aa.get("changed_fields"),
                        [],
                        f"Expected empty changed_fields list: {diff_aa}",
                    )

                    # 4. Diff against missing profile -> 404 with error
                    st_404, missing = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/diff?a={q_pid1}&b=missing-id",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for missing profile id, got {st_404}: {missing}",
                    )
                    self.assertIsInstance(missing, dict)
                    self.assertIn("error", missing)
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_engines_summary_endpoint(self) -> None:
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
                    # Fetch engines summary on fresh data dir: GET /api/v1/engines/summary -> 200
                    st_sum, summary = _request_json(conn, "GET", "/api/v1/engines/summary")
                    self.assertEqual(
                        st_sum,
                        200,
                        f"Unexpected GET /api/v1/engines/summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    for field in (
                        "total_registered",
                        "valid_count",
                        "invalid_count",
                    ):
                        val = summary.get(field)
                        self.assertIsInstance(val, int, f"{field} must be int: {summary}")
                        self.assertNotIsInstance(val, bool, f"{field} must not be bool: {summary}")
                        self.assertEqual(
                            val,
                            0,
                            f"Expected {field} == 0 on fresh data dir: {summary}",
                        )

                    by_engine = summary.get("by_engine")
                    self.assertIsInstance(
                        by_engine,
                        dict,
                        f"by_engine must be dict: {summary}",
                    )
                    for engine_name, count in by_engine.items():
                        self.assertIsInstance(
                            count,
                            int,
                            f"by_engine[{engine_name!r}] must be int: {summary}",
                        )
                        self.assertNotIsInstance(
                            count,
                            bool,
                            f"by_engine[{engine_name!r}] must not be bool: {summary}",
                        )
                        self.assertEqual(
                            count,
                            0,
                            f"Expected by_engine[{engine_name!r}] == 0 on fresh data dir: {summary}",
                        )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
