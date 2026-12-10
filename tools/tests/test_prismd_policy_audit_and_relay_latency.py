# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Policy Audit & Proxy Relay Latency Summary Tests."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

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


class TestPrismdPolicyAuditAndRelayLatency(unittest.TestCase):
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
            relay_info.get("profile_id"),
            profile_id,
            f"Unexpected profile_id in relay response: {relay_info}",
        )
        return relay_info

    def test_01_fleet_policy_audit(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/policy-audit on an empty fleet
                    st_empty, empty_audit, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/policy-audit",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/policy-audit response: {empty_audit}",
                    )
                    self.assertIsInstance(empty_audit, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_audit.get("total_profiles"),
                            "total_profiles",
                            empty_audit,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_audit}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_audit.get("compliant_profiles"),
                            "compliant_profiles",
                            empty_audit,
                        ),
                        0,
                        f"Expected compliant_profiles == 0 on empty fleet: {empty_audit}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_audit.get("non_compliant_profiles"),
                            "non_compliant_profiles",
                            empty_audit,
                        ),
                        0,
                        f"Expected non_compliant_profiles == 0 on empty fleet: {empty_audit}",
                    )
                    empty_pct = self._assert_non_bool_number(
                        empty_audit.get("compliance_pct"),
                        "compliance_pct",
                        empty_audit,
                    )
                    self.assertLess(
                        abs(empty_pct - 0.0),
                        0.01,
                        f"Expected compliance_pct == 0.0 on empty fleet: {empty_audit}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_audit.get("total_findings"),
                            "total_findings",
                            empty_audit,
                        ),
                        0,
                        f"Expected total_findings == 0 on empty fleet: {empty_audit}",
                    )
                    empty_profiles = empty_audit.get("profiles")
                    self.assertIsInstance(
                        empty_profiles,
                        list,
                        f"profiles must be list on empty fleet: {empty_audit}",
                    )
                    self.assertEqual(
                        len(empty_profiles),
                        0,
                        f"Expected empty profiles list on empty fleet: {empty_audit}",
                    )

                    # 2. Populate fleet with profiles using real-windows11-rtx4070-us
                    pid1 = self._create_profile(
                        conn,
                        "PolicyAudit-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    pid2 = self._create_profile(
                        conn,
                        "PolicyAudit-Win11-2",
                        engine_flavor="gecko",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    # 3. Query GET /api/v1/fleet/policy-audit on populated fleet
                    st_after, after_audit, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/policy-audit",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/policy-audit response: {after_audit}",
                    )
                    self.assertIsInstance(after_audit, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_audit.get("total_profiles"),
                        "total_profiles",
                        after_audit,
                    )
                    compliant_profiles = self._assert_non_bool_int(
                        after_audit.get("compliant_profiles"),
                        "compliant_profiles",
                        after_audit,
                    )
                    non_compliant_profiles = self._assert_non_bool_int(
                        after_audit.get("non_compliant_profiles"),
                        "non_compliant_profiles",
                        after_audit,
                    )
                    compliance_pct = self._assert_non_bool_number(
                        after_audit.get("compliance_pct"),
                        "compliance_pct",
                        after_audit,
                    )
                    total_findings = self._assert_non_bool_int(
                        after_audit.get("total_findings"),
                        "total_findings",
                        after_audit,
                    )

                    self.assertEqual(
                        total_profiles,
                        2,
                        f"Expected total_profiles == 2: {after_audit}",
                    )
                    self.assertEqual(
                        compliant_profiles,
                        2,
                        f"Expected compliant_profiles == 2: {after_audit}",
                    )
                    self.assertEqual(
                        non_compliant_profiles,
                        0,
                        f"Expected non_compliant_profiles == 0: {after_audit}",
                    )
                    self.assertEqual(
                        compliant_profiles + non_compliant_profiles,
                        total_profiles,
                        f"Expected compliant + non_compliant == total_profiles: {after_audit}",
                    )
                    self.assertLess(
                        abs(compliance_pct - 100.0),
                        0.01,
                        f"Expected compliance_pct == 100.0: {after_audit}",
                    )
                    self.assertEqual(
                        total_findings,
                        0,
                        f"Expected total_findings == 0 for compliant profiles: {after_audit}",
                    )

                    profiles = after_audit.get("profiles")
                    self.assertIsInstance(
                        profiles,
                        list,
                        f"profiles must be list: {after_audit}",
                    )
                    self.assertEqual(
                        len(profiles),
                        2,
                        f"Expected 2 profile entries in policy audit: {after_audit}",
                    )

                    seen_ids: set[str] = set()
                    findings_sum = 0
                    for entry in profiles:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"profiles[] element must be dict: {after_audit}",
                        )
                        pid = entry.get("profile_id")
                        self.assertIsInstance(
                            pid,
                            str,
                            f"profiles[].profile_id must be str: {entry}",
                        )
                        seen_ids.add(pid)
                        self.assertIsInstance(
                            entry.get("name"),
                            str,
                            f"profiles[].name must be str: {entry}",
                        )
                        self.assertIs(
                            entry.get("compliant"),
                            True,
                            f"Expected compliant == True for valid profile: {entry}",
                        )
                        fc = self._assert_non_bool_int(
                            entry.get("finding_count"),
                            "profiles[].finding_count",
                            entry,
                        )
                        self.assertEqual(
                            fc,
                            0,
                            f"Expected finding_count == 0 for valid profile: {entry}",
                        )
                        findings = entry.get("findings")
                        self.assertIsInstance(
                            findings,
                            list,
                            f"profiles[].findings must be list: {entry}",
                        )
                        self.assertEqual(
                            len(findings),
                            fc,
                            f"Expected len(findings) == finding_count: {entry}",
                        )
                        findings_sum += fc

                    self.assertEqual(
                        seen_ids,
                        {pid1, pid2},
                        f"Expected policy audit profiles to match created IDs: {after_audit}",
                    )
                    self.assertEqual(
                        findings_sum,
                        total_findings,
                        f"Expected sum(finding_count) == total_findings: {after_audit}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxies_latency_summary(self) -> None:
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
                    # 1. Query GET /api/v1/proxies/latency-summary on empty fleet
                    st_empty, empty_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/latency-summary",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/proxies/latency-summary response: {empty_summary}",
                    )
                    self.assertIsInstance(empty_summary, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("total_configured_relays"),
                            "total_configured_relays",
                            empty_summary,
                        ),
                        0,
                        f"Expected total_configured_relays == 0 on empty fleet: {empty_summary}",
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
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("inactive_relays"),
                            "inactive_relays",
                            empty_summary,
                        ),
                        0,
                        f"Expected inactive_relays == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("http_relays"),
                            "http_relays",
                            empty_summary,
                        ),
                        0,
                        f"Expected http_relays == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("socks5_relays"),
                            "socks5_relays",
                            empty_summary,
                        ),
                        0,
                        f"Expected socks5_relays == 0 on empty fleet: {empty_summary}",
                    )
                    empty_ratio = self._assert_non_bool_number(
                        empty_summary.get("ready_ratio_pct"),
                        "ready_ratio_pct",
                        empty_summary,
                    )
                    self.assertLess(
                        abs(empty_ratio - 0.0),
                        0.01,
                        f"Expected ready_ratio_pct == 0.0 on empty fleet: {empty_summary}",
                    )
                    empty_relays = empty_summary.get("relays")
                    self.assertIsInstance(
                        empty_relays,
                        list,
                        f"relays must be list on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        len(empty_relays),
                        0,
                        f"Expected empty relays list on empty fleet: {empty_summary}",
                    )

                    # 2. Create direct + HTTP proxied + SOCKS5 proxied profiles
                    _pid_direct = self._create_profile(
                        conn,
                        "RelayLatency-Direct-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    pid_http = self._create_profile(
                        conn,
                        "RelayLatency-HTTP-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    pid_socks5 = self._create_profile(
                        conn,
                        "RelayLatency-SOCKS5-1",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    self._start_relay(conn, pid_http, "http", 18080)
                    self._start_relay(conn, pid_socks5, "socks5", 11080)

                    # 3. Query GET /api/v1/proxies/latency-summary after configuring relays
                    st_after, after_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/latency-summary",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/proxies/latency-summary response: {after_summary}",
                    )
                    self.assertIsInstance(after_summary, dict)

                    total_configured = self._assert_non_bool_int(
                        after_summary.get("total_configured_relays"),
                        "total_configured_relays",
                        after_summary,
                    )
                    active_relays = self._assert_non_bool_int(
                        after_summary.get("active_relays"),
                        "active_relays",
                        after_summary,
                    )
                    inactive_relays = self._assert_non_bool_int(
                        after_summary.get("inactive_relays"),
                        "inactive_relays",
                        after_summary,
                    )
                    http_relays = self._assert_non_bool_int(
                        after_summary.get("http_relays"),
                        "http_relays",
                        after_summary,
                    )
                    socks5_relays = self._assert_non_bool_int(
                        after_summary.get("socks5_relays"),
                        "socks5_relays",
                        after_summary,
                    )
                    ready_ratio = self._assert_non_bool_number(
                        after_summary.get("ready_ratio_pct"),
                        "ready_ratio_pct",
                        after_summary,
                    )

                    self.assertEqual(
                        total_configured,
                        2,
                        f"Expected total_configured_relays == 2: {after_summary}",
                    )
                    self.assertEqual(
                        active_relays,
                        2,
                        f"Expected active_relays == 2: {after_summary}",
                    )
                    self.assertEqual(
                        inactive_relays,
                        0,
                        f"Expected inactive_relays == 0: {after_summary}",
                    )
                    self.assertEqual(
                        active_relays + inactive_relays,
                        total_configured,
                        f"Expected active + inactive == total_configured_relays: {after_summary}",
                    )
                    self.assertEqual(
                        http_relays,
                        1,
                        f"Expected http_relays == 1: {after_summary}",
                    )
                    self.assertEqual(
                        socks5_relays,
                        1,
                        f"Expected socks5_relays == 1: {after_summary}",
                    )
                    self.assertLess(
                        abs(ready_ratio - 100.0),
                        0.01,
                        f"Expected ready_ratio_pct == 100.0: {after_summary}",
                    )

                    relays = after_summary.get("relays")
                    self.assertIsInstance(
                        relays,
                        list,
                        f"relays must be list: {after_summary}",
                    )
                    self.assertEqual(
                        len(relays),
                        2,
                        f"Expected 2 relay items in latency summary: {after_summary}",
                    )

                    by_profile: dict[str, dict] = {}
                    for entry in relays:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"relays[] element must be dict: {after_summary}",
                        )
                        pid = entry.get("profile_id")
                        self.assertIsInstance(
                            pid,
                            str,
                            f"relays[].profile_id must be str: {entry}",
                        )
                        self.assertIsInstance(
                            entry.get("scheme"),
                            str,
                            f"relays[].scheme must be str: {entry}",
                        )
                        self.assertIs(
                            entry.get("active"),
                            True,
                            f"Expected active == True for started relay: {entry}",
                        )
                        by_profile[pid] = entry

                    self.assertEqual(
                        set(by_profile.keys()),
                        {pid_http, pid_socks5},
                        f"Expected relay entries for HTTP and SOCKS5 profiles: {after_summary}",
                    )
                    self.assertEqual(
                        by_profile[pid_http].get("scheme"),
                        "http",
                        f"Expected scheme == 'http' for {pid_http}: {by_profile[pid_http]}",
                    )
                    self.assertEqual(
                        by_profile[pid_socks5].get("scheme"),
                        "socks5",
                        f"Expected scheme == 'socks5' for {pid_socks5}: {by_profile[pid_socks5]}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_policy_audit_and_relay_latency_endpoints(self) -> None:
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
                    "/api/v1/fleet/policy-audit",
                    "/api/v1/proxies/latency-summary",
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
