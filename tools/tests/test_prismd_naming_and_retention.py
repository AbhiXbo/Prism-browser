# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Naming & Snapshot Retention Plan Tests."""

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


class TestPrismdNamingAndRetention(unittest.TestCase):
    def test_01_profile_name_check_endpoint(self) -> None:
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
                    # 1. Check availability before creation -> 200, valid=True, available=True, slug="alpha-profile"
                    st_before, res_before = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/check-name?name=Alpha-Profile",
                    )
                    self.assertEqual(
                        st_before,
                        200,
                        f"Unexpected GET /api/v1/profiles/check-name response: {res_before}",
                    )
                    self.assertIsInstance(res_before, dict)
                    self.assertIs(
                        res_before.get("valid"),
                        True,
                        f"Expected valid is True: {res_before}",
                    )
                    self.assertIs(
                        res_before.get("available"),
                        True,
                        f"Expected available is True before creation: {res_before}",
                    )
                    self.assertEqual(
                        res_before.get("slug"),
                        "alpha-profile",
                        f"Unexpected slug: {res_before}",
                    )

                    # 2. Create profile "Alpha-Profile"
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Alpha-Profile",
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

                    # 3. Check availability for slug/case collision -> 200, valid=True, available=False
                    st_after, res_after = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/check-name?name=alpha-profile",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/profiles/check-name response after creation: {res_after}",
                    )
                    self.assertIsInstance(res_after, dict)
                    self.assertIs(
                        res_after.get("valid"),
                        True,
                        f"Expected valid is True after creation: {res_after}",
                    )
                    self.assertIs(
                        res_after.get("available"),
                        False,
                        f"Expected available is False after creation: {res_after}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_snapshot_retention_plan_endpoint(self) -> None:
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
                            "name": "Retention-Test-Profile",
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
                    q_pid = quote(pid, safe="")

                    # 2. Create 2 snapshots for the profile
                    for idx in (1, 2):
                        st_snap, snap = _request_json(
                            conn,
                            "POST",
                            f"/api/v1/profiles/{q_pid}/snapshots",
                            {"label": f"retention-snap-{idx}"},
                        )
                        self.assertEqual(
                            st_snap,
                            201,
                            f"Snapshot {idx} creation failed: {snap}",
                        )
                        snapshot_id = str(snap.get("snapshot_id", ""))
                        self.assertTrue(
                            snapshot_id,
                            f"Missing snapshot_id in response {idx}: {snap}",
                        )

                    # 3. Query retention plan with keep=1
                    st_plan, plan = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{q_pid}/snapshots/retention-plan?keep=1",
                    )
                    self.assertEqual(
                        st_plan,
                        200,
                        f"Unexpected GET /api/v1/profiles/{q_pid}/snapshots/retention-plan response: {plan}",
                    )
                    self.assertIsInstance(plan, dict)

                    total_snapshots = plan.get("total_snapshots")
                    self.assertIsInstance(
                        total_snapshots,
                        int,
                        f"total_snapshots must be int: {plan}",
                    )
                    self.assertNotIsInstance(
                        total_snapshots,
                        bool,
                        f"total_snapshots must not be bool: {plan}",
                    )
                    self.assertEqual(
                        total_snapshots,
                        2,
                        f"Expected total_snapshots == 2: {plan}",
                    )

                    keep_count = plan.get("keep_count")
                    self.assertIsInstance(
                        keep_count,
                        int,
                        f"keep_count must be int: {plan}",
                    )
                    self.assertNotIsInstance(
                        keep_count,
                        bool,
                        f"keep_count must not be bool: {plan}",
                    )
                    self.assertEqual(
                        keep_count,
                        1,
                        f"Expected keep_count == 1: {plan}",
                    )

                    prune_count = plan.get("prune_count")
                    self.assertIsInstance(
                        prune_count,
                        int,
                        f"prune_count must be int: {plan}",
                    )
                    self.assertNotIsInstance(
                        prune_count,
                        bool,
                        f"prune_count must not be bool: {plan}",
                    )
                    self.assertEqual(
                        prune_count,
                        1,
                        f"Expected prune_count == 1: {plan}",
                    )

                    prune_snapshot_ids = plan.get("prune_snapshot_ids")
                    self.assertIsInstance(
                        prune_snapshot_ids,
                        list,
                        f"prune_snapshot_ids must be list: {plan}",
                    )
                    self.assertEqual(
                        len(prune_snapshot_ids),
                        1,
                        f"Expected len(prune_snapshot_ids) == 1: {plan}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
