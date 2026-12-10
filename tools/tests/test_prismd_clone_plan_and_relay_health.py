# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Profile Clone Plan & Proxy Relay Health Tests."""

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


class TestPrismdClonePlanAndRelayHealth(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def test_01_profile_clone_plan_and_not_found(self) -> None:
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
                    # 1. Create a profile bound to real-windows11-rtx4070-us
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "ClonePlan-Source-Win11",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_prof,
                        201,
                        f"Profile creation failed: {prof}",
                    )
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )

                    # 2. Request clone plan with count=3
                    encoded_pid = quote(pid, safe="")
                    st_plan, plan, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/clone-plan?count=3",
                    )
                    self.assertEqual(
                        st_plan,
                        200,
                        f"Unexpected GET /api/v1/profiles/{pid}/clone-plan?count=3 response: {plan}",
                    )
                    self.assertIsInstance(plan, dict)

                    clamped_count = self._assert_non_bool_int(
                        plan.get("clamped_count"),
                        "clamped_count",
                        plan,
                    )
                    self.assertEqual(
                        clamped_count,
                        3,
                        f"Expected clamped_count == 3: {plan}",
                    )

                    self.assertEqual(
                        plan.get("source_os_family"),
                        "windows",
                        f"Expected source_os_family == 'windows': {plan}",
                    )

                    slots = plan.get("slots")
                    self.assertIsInstance(slots, list, f"slots must be list: {plan}")
                    self.assertEqual(
                        len(slots),
                        3,
                        f"Expected len(slots) == 3: {plan}",
                    )

                    suggested_names: list[str] = []
                    for slot in slots:
                        self.assertIsInstance(slot, dict, f"Each slot must be dict: {slot}")
                        suggested_name = slot.get("suggested_name")
                        self.assertIsInstance(
                            suggested_name,
                            str,
                            f"suggested_name must be str: {slot}",
                        )
                        self.assertTrue(
                            suggested_name,
                            f"suggested_name must be non-empty: {slot}",
                        )
                        suggested_names.append(suggested_name)

                        recommended_anchor = slot.get("recommended_anchor_id")
                        self.assertIsInstance(
                            recommended_anchor,
                            str,
                            f"recommended_anchor_id must be str: {slot}",
                        )
                        self.assertTrue(
                            recommended_anchor,
                            f"recommended_anchor_id must be non-empty: {slot}",
                        )

                    self.assertEqual(
                        len(set(suggested_names)),
                        len(suggested_names),
                        f"Expected unique suggested_name values: {suggested_names}",
                    )

                    # 3. Unknown profile ID must return 404
                    st_404, missing, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/profiles/prof-unknown-clone-plan-404/clone-plan?count=3",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for unknown profile ID, got {st_404}: {missing}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_proxy_relay_health_empty_healthy_and_orphaned(self) -> None:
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
                    # 1. Empty relays -> HTTP 200 and status == "healthy"
                    st_empty, health_empty, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/health",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected GET /api/v1/proxies/health (empty) response: {health_empty}",
                    )
                    self.assertIsInstance(health_empty, dict)
                    self.assertEqual(
                        health_empty.get("status"),
                        "healthy",
                        f"Expected status == 'healthy' on empty relays: {health_empty}",
                    )

                    # 2. Create a profile and start an authenticated relay for it
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "RelayHealth-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof}")

                    st_start, relay_info, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/start",
                        {
                            "profile_id": pid,
                            "upstream_scheme": "http",
                            "upstream_host": "127.0.0.1",
                            "upstream_port": 18080,
                            "username": "relay-user",
                            "password": "relay-secret",
                        },
                    )
                    self.assertEqual(
                        st_start,
                        201,
                        f"Authenticated relay start failed: {relay_info}",
                    )
                    self.assertIs(
                        relay_info.get("authenticated"),
                        True,
                        f"Expected authenticated is True: {relay_info}",
                    )

                    # 3. Verify healthy authenticated relay metrics
                    st_healthy, health_active, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/health",
                    )
                    self.assertEqual(
                        st_healthy,
                        200,
                        f"Unexpected GET /api/v1/proxies/health (active) response: {health_active}",
                    )
                    self.assertIsInstance(health_active, dict)
                    self.assertEqual(
                        self._assert_non_bool_int(
                            health_active.get("total_relays"),
                            "total_relays",
                            health_active,
                        ),
                        1,
                        f"Expected total_relays == 1: {health_active}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            health_active.get("healthy_relays"),
                            "healthy_relays",
                            health_active,
                        ),
                        1,
                        f"Expected healthy_relays == 1: {health_active}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            health_active.get("authenticated_relays"),
                            "authenticated_relays",
                            health_active,
                        ),
                        1,
                        f"Expected authenticated_relays == 1: {health_active}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            health_active.get("orphaned_relays"),
                            "orphaned_relays",
                            health_active,
                        ),
                        0,
                        f"Expected orphaned_relays == 0: {health_active}",
                    )
                    self.assertEqual(
                        health_active.get("status"),
                        "healthy",
                        f"Expected status == 'healthy': {health_active}",
                    )

                    # 4. Delete the profile and re-check relay health for orphaned relay
                    encoded_pid = quote(pid, safe="")
                    st_del, del_resp, _ = _request_json(
                        conn,
                        "DELETE",
                        f"/api/v1/profiles/{encoded_pid}",
                    )
                    self.assertEqual(
                        st_del,
                        200,
                        f"Profile deletion failed: {del_resp}",
                    )

                    # Start a relay referencing the deleted profile ID to verify orphaned-relay detection
                    st_orph_start, orph_start_resp, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/start",
                        {
                            "profile_id": pid,
                            "upstream_scheme": "http",
                            "upstream_host": "198.51.100.77",
                            "upstream_port": 3128,
                        },
                    )
                    self.assertEqual(
                        st_orph_start,
                        201,
                        f"Orphan relay start failed: {orph_start_resp}",
                    )

                    st_degraded, health_orphaned, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/proxies/health",
                    )
                    self.assertEqual(
                        st_degraded,
                        200,
                        f"Unexpected GET /api/v1/proxies/health (after delete) response: {health_orphaned}",
                    )
                    self.assertIsInstance(health_orphaned, dict)
                    self.assertEqual(
                        self._assert_non_bool_int(
                            health_orphaned.get("orphaned_relays"),
                            "orphaned_relays",
                            health_orphaned,
                        ),
                        1,
                        f"Expected orphaned_relays == 1: {health_orphaned}",
                    )
                    self.assertEqual(
                        health_orphaned.get("status"),
                        "degraded",
                        f"Expected status == 'degraded': {health_orphaned}",
                    )

                    issues = health_orphaned.get("issues")
                    self.assertIsInstance(
                        issues,
                        list,
                        f"issues must be list: {health_orphaned}",
                    )
                    issue_codes = [
                        item.get("code") if isinstance(item, dict) else item
                        for item in issues
                    ]
                    self.assertIn(
                        "ORPHANED_RELAY",
                        issue_codes,
                        f"Expected 'ORPHANED_RELAY' in issues: {health_orphaned}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_clone_plan_and_relay_health_endpoints(self) -> None:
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
                    "/api/v1/profiles/prof-security-check/clone-plan?count=3",
                    "/api/v1/proxies/health",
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
