# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Snapshot Coverage & Engine Patch Summary Tests."""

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


class TestPrismdSnapshotCoverageAndPatchSummary(unittest.TestCase):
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
            f"Snapshot creation failed for '{profile_id}': {snap}",
        )
        snapshot_id = str(snap.get("snapshot_id", ""))
        self.assertTrue(
            snapshot_id,
            f"Missing snapshot_id in snapshot response for '{profile_id}': {snap}",
        )
        self.assertEqual(
            snap.get("profile_id"),
            profile_id,
            f"Unexpected profile_id in snapshot response: {snap}",
        )
        return snapshot_id

    def test_01_fleet_snapshot_coverage(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/snapshot-coverage on an empty fleet
                    st_empty, empty_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/snapshot-coverage",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/snapshot-coverage response: {empty_cov}",
                    )
                    self.assertIsInstance(empty_cov, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("total_profiles"),
                            "total_profiles",
                            empty_cov,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("covered_profiles"),
                            "covered_profiles",
                            empty_cov,
                        ),
                        0,
                        f"Expected covered_profiles == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("uncovered_profiles"),
                            "uncovered_profiles",
                            empty_cov,
                        ),
                        0,
                        f"Expected uncovered_profiles == 0 on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_cov.get("total_snapshots"),
                            "total_snapshots",
                            empty_cov,
                        ),
                        0,
                        f"Expected total_snapshots == 0 on empty fleet: {empty_cov}",
                    )
                    empty_avg = self._assert_non_bool_number(
                        empty_cov.get("avg_snapshots_per_profile"),
                        "avg_snapshots_per_profile",
                        empty_cov,
                    )
                    self.assertLess(
                        abs(empty_avg - 0.0),
                        0.01,
                        f"Expected avg_snapshots_per_profile == 0.0 on empty fleet: {empty_cov}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_cov.get("coverage_pct"),
                        "coverage_pct",
                        empty_cov,
                    )
                    self.assertLess(
                        abs(empty_pct - 0.0),
                        0.01,
                        f"Expected coverage_pct == 0.0 on empty fleet: {empty_cov}",
                    )
                    empty_uncovered = empty_cov.get("uncovered_profile_ids")
                    self.assertIsInstance(
                        empty_uncovered,
                        list,
                        f"uncovered_profile_ids must be list on empty fleet: {empty_cov}",
                    )
                    self.assertEqual(
                        empty_uncovered,
                        [],
                        f"Expected empty uncovered_profile_ids on empty fleet: {empty_cov}",
                    )

                    # 2. Create two profiles without taking any snapshots
                    pid1 = self._create_profile(
                        conn,
                        "SnapshotCoverage-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    pid2 = self._create_profile(
                        conn,
                        "SnapshotCoverage-Win11-2",
                        engine_flavor="gecko",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    st_unsnap, unsnap_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/snapshot-coverage",
                    )
                    self.assertEqual(
                        st_unsnap,
                        200,
                        f"Unexpected GET /api/v1/fleet/snapshot-coverage response (no snapshots): {unsnap_cov}",
                    )
                    self.assertIsInstance(unsnap_cov, dict)

                    total_unsnap = self._assert_non_bool_int(
                        unsnap_cov.get("total_profiles"),
                        "total_profiles",
                        unsnap_cov,
                    )
                    covered_unsnap = self._assert_non_bool_int(
                        unsnap_cov.get("covered_profiles"),
                        "covered_profiles",
                        unsnap_cov,
                    )
                    uncovered_unsnap = self._assert_non_bool_int(
                        unsnap_cov.get("uncovered_profiles"),
                        "uncovered_profiles",
                        unsnap_cov,
                    )
                    snaps_unsnap = self._assert_non_bool_int(
                        unsnap_cov.get("total_snapshots"),
                        "total_snapshots",
                        unsnap_cov,
                    )
                    avg_unsnap = self._assert_non_bool_number(
                        unsnap_cov.get("avg_snapshots_per_profile"),
                        "avg_snapshots_per_profile",
                        unsnap_cov,
                    )
                    pct_unsnap = self._assert_non_bool_number(
                        unsnap_cov.get("coverage_pct"),
                        "coverage_pct",
                        unsnap_cov,
                    )

                    self.assertEqual(total_unsnap, 2, f"Expected total_profiles == 2: {unsnap_cov}")
                    self.assertEqual(covered_unsnap, 0, f"Expected covered_profiles == 0: {unsnap_cov}")
                    self.assertEqual(uncovered_unsnap, 2, f"Expected uncovered_profiles == 2: {unsnap_cov}")
                    self.assertEqual(
                        covered_unsnap + uncovered_unsnap,
                        total_unsnap,
                        f"Expected covered + uncovered == total_profiles: {unsnap_cov}",
                    )
                    self.assertEqual(snaps_unsnap, 0, f"Expected total_snapshots == 0: {unsnap_cov}")
                    self.assertLess(
                        abs(avg_unsnap - 0.0),
                        0.01,
                        f"Expected avg_snapshots_per_profile == 0.0: {unsnap_cov}",
                    )
                    self.assertLess(
                        abs(pct_unsnap - 0.0),
                        0.01,
                        f"Expected coverage_pct == 0.0: {unsnap_cov}",
                    )

                    uncovered_ids_unsnap = unsnap_cov.get("uncovered_profile_ids")
                    self.assertIsInstance(
                        uncovered_ids_unsnap,
                        list,
                        f"uncovered_profile_ids must be list: {unsnap_cov}",
                    )
                    self.assertEqual(
                        len(uncovered_ids_unsnap),
                        2,
                        f"Expected 2 uncovered profile IDs: {unsnap_cov}",
                    )
                    for uid in uncovered_ids_unsnap:
                        self.assertIsInstance(
                            uid,
                            str,
                            f"uncovered_profile_ids[] must be str: {unsnap_cov}",
                        )
                    self.assertEqual(
                        set(uncovered_ids_unsnap),
                        {pid1, pid2},
                        f"Expected both profiles in uncovered_profile_ids: {unsnap_cov}",
                    )

                    # 3. Take a snapshot for pid1 -> 50% coverage, pid2 remains uncovered
                    self._create_snapshot(conn, pid1, "initial-baseline")

                    st_partial, partial_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/snapshot-coverage",
                    )
                    self.assertEqual(
                        st_partial,
                        200,
                        f"Unexpected GET /api/v1/fleet/snapshot-coverage response (partial): {partial_cov}",
                    )
                    self.assertIsInstance(partial_cov, dict)

                    total_partial = self._assert_non_bool_int(
                        partial_cov.get("total_profiles"),
                        "total_profiles",
                        partial_cov,
                    )
                    covered_partial = self._assert_non_bool_int(
                        partial_cov.get("covered_profiles"),
                        "covered_profiles",
                        partial_cov,
                    )
                    uncovered_partial = self._assert_non_bool_int(
                        partial_cov.get("uncovered_profiles"),
                        "uncovered_profiles",
                        partial_cov,
                    )
                    snaps_partial = self._assert_non_bool_int(
                        partial_cov.get("total_snapshots"),
                        "total_snapshots",
                        partial_cov,
                    )
                    avg_partial = self._assert_non_bool_number(
                        partial_cov.get("avg_snapshots_per_profile"),
                        "avg_snapshots_per_profile",
                        partial_cov,
                    )
                    pct_partial = self._assert_non_bool_number(
                        partial_cov.get("coverage_pct"),
                        "coverage_pct",
                        partial_cov,
                    )

                    self.assertEqual(total_partial, 2, f"Expected total_profiles == 2: {partial_cov}")
                    self.assertEqual(covered_partial, 1, f"Expected covered_profiles == 1: {partial_cov}")
                    self.assertEqual(uncovered_partial, 1, f"Expected uncovered_profiles == 1: {partial_cov}")
                    self.assertEqual(
                        covered_partial + uncovered_partial,
                        total_partial,
                        f"Expected covered + uncovered == total_profiles: {partial_cov}",
                    )
                    self.assertEqual(snaps_partial, 1, f"Expected total_snapshots == 1: {partial_cov}")
                    self.assertLess(
                        abs(avg_partial - 0.5),
                        0.01,
                        f"Expected avg_snapshots_per_profile == 0.5: {partial_cov}",
                    )
                    self.assertLess(
                        abs(pct_partial - 50.0),
                        0.01,
                        f"Expected coverage_pct == 50.0: {partial_cov}",
                    )

                    uncovered_ids_partial = partial_cov.get("uncovered_profile_ids")
                    self.assertIsInstance(
                        uncovered_ids_partial,
                        list,
                        f"uncovered_profile_ids must be list: {partial_cov}",
                    )
                    self.assertEqual(
                        uncovered_ids_partial,
                        [pid2],
                        f"Expected only {pid2} in uncovered_profile_ids: {partial_cov}",
                    )

                    # 4. Take a snapshot for pid2 -> 100% coverage, no uncovered profiles
                    self._create_snapshot(conn, pid2, "second-profile-baseline")

                    st_full, full_cov, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/snapshot-coverage",
                    )
                    self.assertEqual(
                        st_full,
                        200,
                        f"Unexpected GET /api/v1/fleet/snapshot-coverage response (full): {full_cov}",
                    )
                    self.assertIsInstance(full_cov, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            full_cov.get("total_profiles"),
                            "total_profiles",
                            full_cov,
                        ),
                        2,
                        f"Expected total_profiles == 2: {full_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            full_cov.get("covered_profiles"),
                            "covered_profiles",
                            full_cov,
                        ),
                        2,
                        f"Expected covered_profiles == 2: {full_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            full_cov.get("uncovered_profiles"),
                            "uncovered_profiles",
                            full_cov,
                        ),
                        0,
                        f"Expected uncovered_profiles == 0: {full_cov}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            full_cov.get("total_snapshots"),
                            "total_snapshots",
                            full_cov,
                        ),
                        2,
                        f"Expected total_snapshots == 2: {full_cov}",
                    )
                    avg_full = self._assert_non_bool_number(
                        full_cov.get("avg_snapshots_per_profile"),
                        "avg_snapshots_per_profile",
                        full_cov,
                    )
                    self.assertLess(
                        abs(avg_full - 1.0),
                        0.01,
                        f"Expected avg_snapshots_per_profile == 1.0: {full_cov}",
                    )
                    pct_full = self._assert_non_bool_number(
                        full_cov.get("coverage_pct"),
                        "coverage_pct",
                        full_cov,
                    )
                    self.assertLess(
                        abs(pct_full - 100.0),
                        0.01,
                        f"Expected coverage_pct == 100.0: {full_cov}",
                    )
                    uncovered_ids_full = full_cov.get("uncovered_profile_ids")
                    self.assertIsInstance(
                        uncovered_ids_full,
                        list,
                        f"uncovered_profile_ids must be list: {full_cov}",
                    )
                    self.assertEqual(
                        uncovered_ids_full,
                        [],
                        f"Expected empty uncovered_profile_ids at 100% coverage: {full_cov}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_engines_patch_summary(self) -> None:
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
                    st_summary, summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/engines/patch-summary",
                    )
                    self.assertEqual(
                        st_summary,
                        200,
                        f"Unexpected GET /api/v1/engines/patch-summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    self.assertIs(
                        summary.get("chromium_series_present"),
                        True,
                        f"Expected chromium_series_present == True: {summary}",
                    )
                    self.assertIs(
                        summary.get("gecko_series_present"),
                        True,
                        f"Expected gecko_series_present == True: {summary}",
                    )

                    chromium_patches = self._assert_non_bool_int(
                        summary.get("chromium_patches"),
                        "chromium_patches",
                        summary,
                    )
                    gecko_patches = self._assert_non_bool_int(
                        summary.get("gecko_patches"),
                        "gecko_patches",
                        summary,
                    )
                    total_patches = self._assert_non_bool_int(
                        summary.get("total_patches"),
                        "total_patches",
                        summary,
                    )

                    self.assertGreaterEqual(
                        chromium_patches,
                        310,
                        f"Expected chromium_patches >= 310: {summary}",
                    )
                    self.assertGreaterEqual(
                        gecko_patches,
                        305,
                        f"Expected gecko_patches >= 305: {summary}",
                    )
                    self.assertEqual(
                        total_patches,
                        chromium_patches + gecko_patches,
                        f"Expected total_patches == chromium_patches + gecko_patches: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_snapshot_coverage_and_patch_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/snapshot-coverage",
                    "/api/v1/engines/patch-summary",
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
