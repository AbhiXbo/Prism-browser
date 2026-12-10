# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Proxy Protocol Summary & Snapshot Age Report Tests."""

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


class TestPrismdProxyProtocolAndSnapshotAge(unittest.TestCase):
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

    def _start_relay(
        self,
        conn: http.client.HTTPConnection,
        profile_id: str,
        upstream_scheme: str,
        upstream_port: int,
    ) -> dict:
        status, relay_info, _ = _request_json(
            conn,
            "POST",
            "/api/v1/proxies/start",
            {
                "profile_id": profile_id,
                "upstream_scheme": upstream_scheme,
                "upstream_host": "127.0.0.1",
                "upstream_port": upstream_port,
            },
        )
        self.assertEqual(
            status,
            201,
            f"Proxy relay start ({upstream_scheme}) failed for '{profile_id}': {relay_info}",
        )
        self.assertEqual(
            relay_info.get("upstream_scheme"),
            upstream_scheme,
            f"Unexpected upstream_scheme in relay response: {relay_info}",
        )
        return relay_info

    def test_01_proxies_protocol_summary(self) -> None:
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
                    # 1. Query GET /api/v1/proxies/protocol-summary on an empty fleet
                    st_empty, empty_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/protocol-summary",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/proxies/protocol-summary response: {empty_summary}",
                    )
                    self.assertIsInstance(empty_summary, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("total_profiles"),
                            "total_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("profiles_with_proxy"),
                            "profiles_with_proxy",
                            empty_summary,
                        ),
                        0,
                        f"Expected profiles_with_proxy == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("profiles_without_proxy"),
                            "profiles_without_proxy",
                            empty_summary,
                        ),
                        0,
                        f"Expected profiles_without_proxy == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("active_relays"),
                            "active_relays",
                            empty_summary,
                        ),
                        0,
                        f"Expected active_relays == 0 on empty fleet: {empty_summary}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_summary.get("relay_coverage_pct"),
                        "relay_coverage_pct",
                        empty_summary,
                    )
                    self.assertLess(
                        abs(empty_pct - 0.0),
                        0.01,
                        f"Expected relay_coverage_pct == 0.0 on empty fleet: {empty_summary}",
                    )
                    empty_by_protocol = empty_summary.get("by_protocol")
                    self.assertIsInstance(
                        empty_by_protocol,
                        list,
                        f"by_protocol must be list: {empty_summary}",
                    )
                    self.assertEqual(
                        len(empty_by_protocol),
                        0,
                        f"Expected empty by_protocol list: {empty_summary}",
                    )

                    # 2. Create 3 profiles: 1 direct, 1 http relay, 1 socks5 relay
                    _pid_direct = self._create_profile(conn, "Proxy-Direct-Profile")
                    pid_http = self._create_profile(conn, "Proxy-HTTP-Profile")
                    pid_socks5 = self._create_profile(conn, "Proxy-SOCKS5-Profile")

                    self._start_relay(conn, pid_http, "http", 18080)
                    self._start_relay(conn, pid_socks5, "socks5", 11080)

                    # 3. Query GET /api/v1/proxies/protocol-summary after configuring relays
                    st_after, after_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/protocol-summary",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/proxies/protocol-summary response: {after_summary}",
                    )
                    self.assertIsInstance(after_summary, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_summary.get("total_profiles"),
                            "total_profiles",
                            after_summary,
                        ),
                        3,
                        f"Expected total_profiles == 3: {after_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_summary.get("profiles_with_proxy"),
                            "profiles_with_proxy",
                            after_summary,
                        ),
                        2,
                        f"Expected profiles_with_proxy == 2: {after_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_summary.get("profiles_without_proxy"),
                            "profiles_without_proxy",
                            after_summary,
                        ),
                        1,
                        f"Expected profiles_without_proxy == 1: {after_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_summary.get("active_relays"),
                            "active_relays",
                            after_summary,
                        ),
                        2,
                        f"Expected active_relays == 2: {after_summary}",
                    )
                    after_pct = self._assert_non_bool_number(
                        after_summary.get("relay_coverage_pct"),
                        "relay_coverage_pct",
                        after_summary,
                    )
                    self.assertLess(
                        abs(after_pct - (200.0 / 3.0)),
                        0.02,
                        f"Expected relay_coverage_pct near 66.67, got {after_pct}: {after_summary}",
                    )

                    by_protocol = after_summary.get("by_protocol")
                    self.assertIsInstance(
                        by_protocol,
                        list,
                        f"by_protocol must be list: {after_summary}",
                    )
                    self.assertEqual(
                        len(by_protocol),
                        3,
                        f"Expected 3 protocol buckets (direct, http, socks5): {after_summary}",
                    )

                    bucket_map: dict[str, dict] = {}
                    total_bucket_count = 0
                    for entry in by_protocol:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_protocol element must be dict: {after_summary}",
                        )
                        proto = entry.get("protocol")
                        self.assertIsInstance(
                            proto,
                            str,
                            f"by_protocol[].protocol must be str: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_protocol[].count",
                            after_summary,
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_protocol[].percentage",
                            after_summary,
                        )
                        self.assertLess(
                            abs(pct - (100.0 / 3.0)),
                            0.02,
                            f"Expected bucket percentage near 33.33 for '{proto}': {entry}",
                        )
                        bucket_map[proto] = entry
                        total_bucket_count += count

                    self.assertEqual(
                        set(bucket_map.keys()),
                        {"direct", "http", "socks5"},
                        f"Unexpected protocols in by_protocol: {after_summary}",
                    )
                    for proto in ("direct", "http", "socks5"):
                        self.assertEqual(
                            bucket_map[proto]["count"],
                            1,
                            f"Expected count == 1 for '{proto}': {after_summary}",
                        )
                    self.assertEqual(
                        total_bucket_count,
                        3,
                        f"Expected sum(by_protocol[].count) == 3: {after_summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_snapshots_age_report(self) -> None:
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
                    # 1. Query GET /api/v1/snapshots/age-report on an empty fleet
                    st_empty, empty_report, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/snapshots/age-report",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/snapshots/age-report response: {empty_report}",
                    )
                    self.assertIsInstance(empty_report, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_report.get("total_profiles"),
                            "total_profiles",
                            empty_report,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_report.get("profiles_with_snapshots"),
                            "profiles_with_snapshots",
                            empty_report,
                        ),
                        0,
                        f"Expected profiles_with_snapshots == 0 on empty fleet: {empty_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_report.get("profiles_without_snapshots"),
                            "profiles_without_snapshots",
                            empty_report,
                        ),
                        0,
                        f"Expected profiles_without_snapshots == 0 on empty fleet: {empty_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_report.get("total_snapshots"),
                            "total_snapshots",
                            empty_report,
                        ),
                        0,
                        f"Expected total_snapshots == 0 on empty fleet: {empty_report}",
                    )
                    empty_cov = self._assert_non_bool_number(
                        empty_report.get("coverage_pct"),
                        "coverage_pct",
                        empty_report,
                    )
                    self.assertLess(
                        abs(empty_cov - 0.0),
                        0.01,
                        f"Expected coverage_pct == 0.0 on empty fleet: {empty_report}",
                    )
                    empty_profiles = empty_report.get("profiles")
                    self.assertIsInstance(
                        empty_profiles,
                        list,
                        f"profiles must be list: {empty_report}",
                    )
                    self.assertEqual(
                        len(empty_profiles),
                        0,
                        f"Expected empty profiles list: {empty_report}",
                    )

                    # 2. Create a profile without taking a snapshot yet
                    profile_name = "Snapshot-Age-Profile-1"
                    pid = self._create_profile(conn, profile_name)

                    st_no_snap, no_snap_report, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/snapshots/age-report",
                    )
                    self.assertEqual(
                        st_no_snap,
                        200,
                        f"Unexpected GET /api/v1/snapshots/age-report response: {no_snap_report}",
                    )
                    self.assertIsInstance(no_snap_report, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            no_snap_report.get("total_profiles"),
                            "total_profiles",
                            no_snap_report,
                        ),
                        1,
                        f"Expected total_profiles == 1: {no_snap_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            no_snap_report.get("profiles_with_snapshots"),
                            "profiles_with_snapshots",
                            no_snap_report,
                        ),
                        0,
                        f"Expected profiles_with_snapshots == 0: {no_snap_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            no_snap_report.get("profiles_without_snapshots"),
                            "profiles_without_snapshots",
                            no_snap_report,
                        ),
                        1,
                        f"Expected profiles_without_snapshots == 1: {no_snap_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            no_snap_report.get("total_snapshots"),
                            "total_snapshots",
                            no_snap_report,
                        ),
                        0,
                        f"Expected total_snapshots == 0: {no_snap_report}",
                    )
                    no_snap_cov = self._assert_non_bool_number(
                        no_snap_report.get("coverage_pct"),
                        "coverage_pct",
                        no_snap_report,
                    )
                    self.assertLess(
                        abs(no_snap_cov - 0.0),
                        0.01,
                        f"Expected coverage_pct == 0.0 before snapshot: {no_snap_report}",
                    )
                    no_snap_profiles = no_snap_report.get("profiles")
                    self.assertIsInstance(
                        no_snap_profiles,
                        list,
                        f"profiles must be list: {no_snap_report}",
                    )
                    self.assertEqual(
                        len(no_snap_profiles),
                        1,
                        f"Expected len(profiles) == 1: {no_snap_report}",
                    )
                    entry_before = no_snap_profiles[0]
                    self.assertIsInstance(
                        entry_before,
                        dict,
                        f"profiles[0] must be dict: {no_snap_report}",
                    )
                    self.assertEqual(
                        entry_before.get("profile_id"),
                        pid,
                        f"Expected profile_id == {pid}: {entry_before}",
                    )
                    self.assertEqual(
                        entry_before.get("name"),
                        profile_name,
                        f"Expected name == {profile_name}: {entry_before}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            entry_before.get("snapshot_count"),
                            "profiles[0].snapshot_count",
                            no_snap_report,
                        ),
                        0,
                        f"Expected snapshot_count == 0: {entry_before}",
                    )
                    self.assertEqual(
                        entry_before.get("status"),
                        "missing",
                        f"Expected status == 'missing': {entry_before}",
                    )

                    # 3. Take a snapshot for the profile
                    encoded_pid = quote(pid, safe="")
                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "snapshot-age-baseline"},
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

                    # 4. Query GET /api/v1/snapshots/age-report after taking a snapshot
                    st_after, after_report, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/snapshots/age-report",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/snapshots/age-report response: {after_report}",
                    )
                    self.assertIsInstance(after_report, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_report.get("total_profiles"),
                            "total_profiles",
                            after_report,
                        ),
                        1,
                        f"Expected total_profiles == 1: {after_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_report.get("profiles_with_snapshots"),
                            "profiles_with_snapshots",
                            after_report,
                        ),
                        1,
                        f"Expected profiles_with_snapshots == 1: {after_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_report.get("profiles_without_snapshots"),
                            "profiles_without_snapshots",
                            after_report,
                        ),
                        0,
                        f"Expected profiles_without_snapshots == 0: {after_report}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_report.get("total_snapshots"),
                            "total_snapshots",
                            after_report,
                        ),
                        1,
                        f"Expected total_snapshots == 1: {after_report}",
                    )
                    after_cov = self._assert_non_bool_number(
                        after_report.get("coverage_pct"),
                        "coverage_pct",
                        after_report,
                    )
                    self.assertLess(
                        abs(after_cov - 100.0),
                        0.01,
                        f"Expected coverage_pct within 0.01 of 100.0, got {after_cov}: {after_report}",
                    )

                    after_profiles = after_report.get("profiles")
                    self.assertIsInstance(
                        after_profiles,
                        list,
                        f"profiles must be list: {after_report}",
                    )
                    self.assertEqual(
                        len(after_profiles),
                        1,
                        f"Expected len(profiles) == 1: {after_report}",
                    )
                    entry_after = after_profiles[0]
                    self.assertIsInstance(
                        entry_after,
                        dict,
                        f"profiles[0] must be dict: {after_report}",
                    )
                    self.assertEqual(
                        entry_after.get("profile_id"),
                        pid,
                        f"Expected profile_id == {pid}: {entry_after}",
                    )
                    self.assertEqual(
                        entry_after.get("name"),
                        profile_name,
                        f"Expected name == {profile_name}: {entry_after}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            entry_after.get("snapshot_count"),
                            "profiles[0].snapshot_count",
                            after_report,
                        ),
                        1,
                        f"Expected snapshot_count == 1: {entry_after}",
                    )
                    self.assertEqual(
                        entry_after.get("latest_snapshot_id"),
                        snapshot_id,
                        f"Expected latest_snapshot_id == {snapshot_id}: {entry_after}",
                    )
                    self.assertEqual(
                        entry_after.get("status"),
                        "fresh",
                        f"Expected status == 'fresh': {entry_after}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_proxy_protocol_and_snapshot_age_endpoints(self) -> None:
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
                    "/api/v1/proxies/protocol-summary",
                    "/api/v1/snapshots/age-report",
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
