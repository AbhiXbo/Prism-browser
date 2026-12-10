# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Audit Log Search & Profile Batch Status Tests."""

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


class TestPrismdAuditQueryAndBatch(unittest.TestCase):
    def test_01_audit_logs_search_endpoint(self) -> None:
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
                    # 1. Create a profile so profile-related audit entries exist
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "AuditSearch-Test-Profile",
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

                    # 2. Search audit logs with event=profile -> 200, count >= 1, every entry event starts with "profile"
                    st_search, search_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/search?event=profile",
                    )
                    self.assertEqual(
                        st_search,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/search?event=profile response: {search_res}",
                    )
                    self.assertIsInstance(search_res, dict)

                    match_count = search_res.get("count")
                    self.assertIsInstance(
                        match_count,
                        int,
                        f"audit-logs/search count must be int: {search_res}",
                    )
                    self.assertNotIsInstance(
                        match_count,
                        bool,
                        f"audit-logs/search count must not be bool: {search_res}",
                    )
                    self.assertGreaterEqual(
                        match_count,
                        1,
                        f"Expected count >= 1 for event=profile: {search_res}",
                    )

                    entries = search_res.get("entries")
                    self.assertIsInstance(
                        entries,
                        list,
                        f"audit-logs/search entries must be list: {search_res}",
                    )
                    self.assertEqual(
                        len(entries),
                        match_count,
                        f"entries length must match count: {search_res}",
                    )
                    for entry in entries:
                        self.assertIsInstance(entry, dict, f"Audit entry must be dict: {entry}")
                        event_name = entry.get("event")
                        self.assertIsInstance(
                            event_name,
                            str,
                            f"Audit entry event must be str: {entry}",
                        )
                        self.assertTrue(
                            event_name.startswith("profile"),
                            f"Expected entry event to start with 'profile': {entry}",
                        )

                    # 3. Search audit logs with event=nonexistent -> 200, count == 0
                    st_empty, empty_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/audit-logs/search?event=nonexistent",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected GET /api/v1/audit-logs/search?event=nonexistent response: {empty_res}",
                    )
                    self.assertIsInstance(empty_res, dict)

                    empty_count = empty_res.get("count")
                    self.assertIsInstance(
                        empty_count,
                        int,
                        f"audit-logs/search nonexistent count must be int: {empty_res}",
                    )
                    self.assertNotIsInstance(
                        empty_count,
                        bool,
                        f"audit-logs/search nonexistent count must not be bool: {empty_res}",
                    )
                    self.assertEqual(
                        empty_count,
                        0,
                        f"Expected count == 0 for event=nonexistent: {empty_res}",
                    )
                    empty_entries = empty_res.get("entries")
                    self.assertIsInstance(
                        empty_entries,
                        list,
                        f"audit-logs/search nonexistent entries must be list: {empty_res}",
                    )
                    self.assertEqual(
                        len(empty_entries),
                        0,
                        f"Expected empty entries list for event=nonexistent: {empty_res}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_profiles_batch_status_endpoint(self) -> None:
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
                            "name": "AlphaTeam-Batch-Profile",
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

                    # 2. Set profile metadata with group_name: "AlphaTeam"
                    q_pid = quote(pid, safe="")
                    st_meta, meta_res = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{q_pid}/meta",
                        {
                            "group_name": "AlphaTeam",
                            "tags_csv": "batch,qa",
                            "notes": "batch status verification",
                        },
                    )
                    self.assertEqual(
                        st_meta,
                        200,
                        f"Unexpected POST /api/v1/profiles/{pid}/meta response: {meta_res}",
                    )

                    # 3. Query batch status -> 200, count == 1, group_name == "AlphaTeam", running is False, relay_active is False
                    st_batch, batch_res = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/batch-status",
                    )
                    self.assertEqual(
                        st_batch,
                        200,
                        f"Unexpected GET /api/v1/profiles/batch-status response: {batch_res}",
                    )
                    self.assertIsInstance(batch_res, dict)

                    batch_count = batch_res.get("count")
                    self.assertIsInstance(
                        batch_count,
                        int,
                        f"batch-status count must be int: {batch_res}",
                    )
                    self.assertNotIsInstance(
                        batch_count,
                        bool,
                        f"batch-status count must not be bool: {batch_res}",
                    )
                    self.assertEqual(
                        batch_count,
                        1,
                        f"Expected batch-status count == 1: {batch_res}",
                    )

                    profiles = batch_res.get("profiles")
                    self.assertIsInstance(
                        profiles,
                        list,
                        f"batch-status profiles must be list: {batch_res}",
                    )
                    self.assertEqual(
                        len(profiles),
                        1,
                        f"Expected 1 profile in batch-status: {batch_res}",
                    )

                    first_profile = profiles[0]
                    self.assertIsInstance(
                        first_profile,
                        dict,
                        f"batch-status profile entry must be dict: {first_profile}",
                    )
                    self.assertEqual(
                        first_profile.get("group_name"),
                        "AlphaTeam",
                        f"Expected group_name == 'AlphaTeam': {first_profile}",
                    )
                    self.assertIs(
                        first_profile.get("running"),
                        False,
                        f"Expected running is False: {first_profile}",
                    )
                    self.assertIs(
                        first_profile.get("relay_active"),
                        False,
                        f"Expected relay_active is False: {first_profile}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
