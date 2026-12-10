# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Sync Status & Anchor GPU Summary Tests."""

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


class TestPrismdSyncStatusAndGpuSummary(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_number(self, value: object, field: str, payload: dict) -> float:
        self.assertIsInstance(value, (int, float), f"{field} must be numeric: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return float(value)

    def _extract_bucket_count(self, entry: object, field: str, payload: dict) -> int:
        self.assertIsInstance(entry, dict, f"{field} element must be dict: {payload}")
        assert isinstance(entry, dict)
        if "count" in entry:
            count_val = entry.get("count")
            key_name = f"{field}[].count"
        elif "anchor_count" in entry:
            count_val = entry.get("anchor_count")
            key_name = f"{field}[].anchor_count"
        else:
            self.fail(f"{field} element missing count/anchor_count: {entry}")
        count = self._assert_non_bool_int(count_val, key_name, payload)
        self.assertGreaterEqual(count, 1, f"{key_name} must be >= 1: {entry}")
        return count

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

    def test_01_fleet_sync_status(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/sync-status on an empty fleet
                    st_empty, empty_sync, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/sync-status",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/sync-status response: {empty_sync}",
                    )
                    self.assertIsInstance(empty_sync, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_sync.get("total_profiles"),
                            "total_profiles",
                            empty_sync,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_sync.get("sync_ready_count"),
                            "sync_ready_count",
                            empty_sync,
                        ),
                        0,
                        f"Expected sync_ready_count == 0 on empty fleet: {empty_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_sync.get("needs_snapshot_count"),
                            "needs_snapshot_count",
                            empty_sync,
                        ),
                        0,
                        f"Expected needs_snapshot_count == 0 on empty fleet: {empty_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_sync.get("total_snapshots"),
                            "total_snapshots",
                            empty_sync,
                        ),
                        0,
                        f"Expected total_snapshots == 0 on empty fleet: {empty_sync}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_sync.get("sync_readiness_pct"),
                        "sync_readiness_pct",
                        empty_sync,
                    )
                    self.assertGreaterEqual(empty_pct, 0.0)
                    self.assertLessEqual(empty_pct, 100.0)

                    empty_profiles = empty_sync.get("profiles")
                    self.assertIsInstance(
                        empty_profiles,
                        list,
                        f"profiles must be list: {empty_sync}",
                    )
                    self.assertEqual(
                        len(empty_profiles),
                        0,
                        f"Expected empty profiles list: {empty_sync}",
                    )

                    # 2. Create a profile bound to "real-windows11-rtx4070-us"
                    pid = self._create_profile(
                        conn,
                        "Sync-Status-Profile-1",
                        "real-windows11-rtx4070-us",
                    )

                    # 3. Take a snapshot for the profile
                    encoded_pid = quote(pid, safe="")
                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "sync-status-baseline"},
                    )
                    self.assertEqual(
                        st_snap,
                        201,
                        f"Snapshot creation failed for '{pid}': {snap}",
                    )
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(
                        snapshot_id,
                        f"Missing snapshot_id in response: {snap}",
                    )

                    # 4. Query GET /api/v1/fleet/sync-status after profile + snapshot
                    st_after, after_sync, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/sync-status",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/sync-status response: {after_sync}",
                    )
                    self.assertIsInstance(after_sync, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_sync.get("total_profiles"),
                            "total_profiles",
                            after_sync,
                        ),
                        1,
                        f"Expected total_profiles == 1: {after_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_sync.get("sync_ready_count"),
                            "sync_ready_count",
                            after_sync,
                        ),
                        1,
                        f"Expected sync_ready_count == 1: {after_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_sync.get("needs_snapshot_count"),
                            "needs_snapshot_count",
                            after_sync,
                        ),
                        0,
                        f"Expected needs_snapshot_count == 0: {after_sync}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_sync.get("total_snapshots"),
                            "total_snapshots",
                            after_sync,
                        ),
                        1,
                        f"Expected total_snapshots == 1: {after_sync}",
                    )
                    after_pct = self._assert_non_bool_number(
                        after_sync.get("sync_readiness_pct"),
                        "sync_readiness_pct",
                        after_sync,
                    )
                    self.assertLess(
                        abs(after_pct - 100.0),
                        0.01,
                        f"Expected sync_readiness_pct within 0.01 of 100.0, got {after_pct}: {after_sync}",
                    )

                    after_profiles = after_sync.get("profiles")
                    self.assertIsInstance(
                        after_profiles,
                        list,
                        f"profiles must be list: {after_sync}",
                    )
                    self.assertEqual(
                        len(after_profiles),
                        1,
                        f"Expected len(profiles) == 1: {after_sync}",
                    )
                    self.assertIsInstance(
                        after_profiles[0],
                        dict,
                        f"profiles[0] must be dict: {after_sync}",
                    )
                    profile_entry_id = after_profiles[0].get("profile_id") or after_profiles[0].get("id")
                    if profile_entry_id is not None:
                        self.assertEqual(
                            profile_entry_id,
                            pid,
                            f"Expected profile entry for {pid}: {after_profiles[0]}",
                        )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_gpu_summary(self) -> None:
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
                    st_gpu, gpu_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/gpu-summary",
                    )
                    self.assertEqual(
                        st_gpu,
                        200,
                        f"Unexpected GET /api/v1/anchors/gpu-summary response: {gpu_summary}",
                    )
                    self.assertIsInstance(gpu_summary, dict)

                    total_anchors = self._assert_non_bool_int(
                        gpu_summary.get("total_anchors"),
                        "total_anchors",
                        gpu_summary,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        158,
                        f"Expected total_anchors >= 158: {gpu_summary}",
                    )

                    unique_gpu_vendors = self._assert_non_bool_int(
                        gpu_summary.get("unique_gpu_vendors"),
                        "unique_gpu_vendors",
                        gpu_summary,
                    )
                    self.assertGreaterEqual(
                        unique_gpu_vendors,
                        1,
                        f"Expected unique_gpu_vendors >= 1: {gpu_summary}",
                    )

                    unique_backends = self._assert_non_bool_int(
                        gpu_summary.get("unique_backends"),
                        "unique_backends",
                        gpu_summary,
                    )
                    self.assertGreaterEqual(
                        unique_backends,
                        1,
                        f"Expected unique_backends >= 1: {gpu_summary}",
                    )

                    by_vendor = gpu_summary.get("by_vendor")
                    self.assertIsInstance(
                        by_vendor,
                        list,
                        f"by_vendor must be list: {gpu_summary}",
                    )
                    self.assertGreaterEqual(
                        len(by_vendor),
                        1,
                        f"by_vendor must be non-empty: {gpu_summary}",
                    )
                    self.assertEqual(
                        len(by_vendor),
                        unique_gpu_vendors,
                        f"Expected len(by_vendor) == unique_gpu_vendors: {gpu_summary}",
                    )
                    vendor_count_sum = sum(
                        self._extract_bucket_count(entry, "by_vendor", gpu_summary)
                        for entry in by_vendor
                    )
                    self.assertEqual(
                        vendor_count_sum,
                        total_anchors,
                        f"Expected by_vendor counts ({vendor_count_sum}) == total_anchors ({total_anchors}): {gpu_summary}",
                    )

                    by_backend = gpu_summary.get("by_backend")
                    self.assertIsInstance(
                        by_backend,
                        list,
                        f"by_backend must be list: {gpu_summary}",
                    )
                    self.assertGreaterEqual(
                        len(by_backend),
                        1,
                        f"by_backend must be non-empty: {gpu_summary}",
                    )
                    self.assertEqual(
                        len(by_backend),
                        unique_backends,
                        f"Expected len(by_backend) == unique_backends: {gpu_summary}",
                    )
                    backend_count_sum = sum(
                        self._extract_bucket_count(entry, "by_backend", gpu_summary)
                        for entry in by_backend
                    )
                    self.assertEqual(
                        backend_count_sum,
                        total_anchors,
                        f"Expected by_backend counts ({backend_count_sum}) == total_anchors ({total_anchors}): {gpu_summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_sync_status_and_gpu_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/sync-status",
                    "/api/v1/anchors/gpu-summary",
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
