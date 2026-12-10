# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Hygiene & Snapshot Diff Tests."""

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


class TestPrismdHygieneAndSnapshotDiff(unittest.TestCase):
    _VALID_GRADES = {"A", "B", "C", "D", "F"}

    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_hygiene_payload(self, payload: dict) -> dict[str, int]:
        self.assertIsInstance(payload, dict)
        score = self._assert_non_bool_int(payload.get("score"), "score", payload)
        self.assertGreaterEqual(score, 0, f"Expected score >= 0: {payload}")
        self.assertLessEqual(score, 100, f"Expected score <= 100: {payload}")

        grade = payload.get("grade")
        self.assertIn(grade, self._VALID_GRADES, f"Unexpected grade: {payload}")

        counters: dict[str, int] = {"score": score}
        for key in ("total_profiles", "valid_anchor_profiles", "proxied_profiles"):
            val = self._assert_non_bool_int(payload.get(key), key, payload)
            self.assertGreaterEqual(val, 0, f"Expected {key} >= 0: {payload}")
            counters[key] = val

        self.assertIsInstance(
            payload.get("audit_chain_valid"),
            bool,
            f"audit_chain_valid must be bool: {payload}",
        )
        self.assertIsInstance(
            payload.get("recommendations"),
            list,
            f"recommendations must be list: {payload}",
        )
        return counters

    def test_01_fleet_hygiene_empty_and_populated(self) -> None:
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
                    # 1. Empty store -> score == 100, grade == "A", audit_chain_valid == True
                    st_empty, data_empty, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/hygiene",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected GET /api/v1/fleet/hygiene (empty) response: {data_empty}",
                    )
                    empty_counters = self._assert_hygiene_payload(data_empty)
                    self.assertEqual(
                        empty_counters["score"],
                        100,
                        f"Expected score == 100 on empty store: {data_empty}",
                    )
                    self.assertEqual(
                        data_empty.get("grade"),
                        "A",
                        f"Expected grade == 'A' on empty store: {data_empty}",
                    )
                    self.assertEqual(
                        empty_counters["total_profiles"],
                        0,
                        f"Expected total_profiles == 0 on empty store: {data_empty}",
                    )
                    self.assertEqual(
                        empty_counters["valid_anchor_profiles"],
                        0,
                        f"Expected valid_anchor_profiles == 0 on empty store: {data_empty}",
                    )
                    self.assertEqual(
                        empty_counters["proxied_profiles"],
                        0,
                        f"Expected proxied_profiles == 0 on empty store: {data_empty}",
                    )
                    self.assertIs(
                        data_empty.get("audit_chain_valid"),
                        True,
                        f"Expected audit_chain_valid == True on empty store: {data_empty}",
                    )

                    # 2. Populate store with a known real anchor profile and an unknown anchor profile
                    st_p1, prof_known, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Hygiene-Known-Anchor",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p1,
                        201,
                        f"Known-anchor profile creation failed: {prof_known}",
                    )
                    pid_known = str(prof_known.get("id", ""))
                    self.assertTrue(
                        pid_known.startswith("prof-"),
                        f"Unexpected known-anchor profile id: {prof_known}",
                    )

                    st_p2, prof_unknown, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Hygiene-Unknown-Anchor",
                            "anchor_id": "unknown-hygiene-anchor-999",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_p2,
                        201,
                        f"Unknown-anchor profile creation failed: {prof_unknown}",
                    )
                    pid_unknown = str(prof_unknown.get("id", ""))
                    self.assertTrue(
                        pid_unknown.startswith("prof-"),
                        f"Unexpected unknown-anchor profile id: {prof_unknown}",
                    )

                    # 3. Populated store hygiene report
                    st_pop, data_pop, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/hygiene",
                    )
                    self.assertEqual(
                        st_pop,
                        200,
                        f"Unexpected GET /api/v1/fleet/hygiene (populated) response: {data_pop}",
                    )
                    pop_counters = self._assert_hygiene_payload(data_pop)
                    self.assertEqual(
                        pop_counters["total_profiles"],
                        2,
                        f"Expected total_profiles == 2: {data_pop}",
                    )
                    self.assertEqual(
                        pop_counters["valid_anchor_profiles"],
                        1,
                        f"Expected valid_anchor_profiles == 1: {data_pop}",
                    )
                    self.assertEqual(
                        pop_counters["proxied_profiles"],
                        0,
                        f"Expected proxied_profiles == 0: {data_pop}",
                    )
                    self.assertIs(
                        data_pop.get("audit_chain_valid"),
                        True,
                        f"Expected audit_chain_valid == True on populated store: {data_pop}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_snapshot_diff_identical_changed_and_errors(self) -> None:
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
                    st_prof, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "SnapshotDiff-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_prof, 201, f"Profile creation failed: {prof}")
                    profile_id = str(prof.get("id", ""))
                    self.assertTrue(
                        profile_id.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )
                    encoded_pid = quote(profile_id, safe="")

                    # 2. Create two snapshots with different labels
                    st_a, snap_a, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "snapshot-alpha"},
                    )
                    self.assertEqual(st_a, 201, f"First snapshot creation failed: {snap_a}")
                    snap_a_id = str(snap_a.get("snapshot_id", ""))
                    self.assertTrue(snap_a_id, f"Missing snapshot_id in first snapshot: {snap_a}")

                    st_b, snap_b, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "snapshot-beta"},
                    )
                    self.assertEqual(st_b, 201, f"Second snapshot creation failed: {snap_b}")
                    snap_b_id = str(snap_b.get("snapshot_id", ""))
                    self.assertTrue(snap_b_id, f"Missing snapshot_id in second snapshot: {snap_b}")
                    self.assertNotEqual(snap_a_id, snap_b_id, "Expected distinct snapshot IDs")

                    encoded_a = quote(snap_a_id, safe="")
                    encoded_b = quote(snap_b_id, safe="")

                    # 3. Diff a vs a -> 200, identical == True, changed_fields == []
                    st_same, diff_same, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/diff?a={encoded_a}&b={encoded_a}",
                    )
                    self.assertEqual(
                        st_same,
                        200,
                        f"Unexpected diff (a == a) response: {diff_same}",
                    )
                    self.assertIsInstance(diff_same, dict)
                    self.assertIs(
                        diff_same.get("identical"),
                        True,
                        f"Expected identical == True for a == a: {diff_same}",
                    )
                    self.assertEqual(
                        diff_same.get("changed_fields"),
                        [],
                        f"Expected changed_fields == [] for a == a: {diff_same}",
                    )

                    # 4. Diff a vs b -> 200, identical == False, len(changed_fields) >= 1, changes non-empty
                    st_diff, diff_ab, _ = _request_json(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/diff?a={encoded_a}&b={encoded_b}",
                    )
                    self.assertEqual(
                        st_diff,
                        200,
                        f"Unexpected diff (a vs b) response: {diff_ab}",
                    )
                    self.assertIsInstance(diff_ab, dict)
                    self.assertIs(
                        diff_ab.get("identical"),
                        False,
                        f"Expected identical == False for a vs b: {diff_ab}",
                    )
                    changed_fields = diff_ab.get("changed_fields")
                    self.assertIsInstance(
                        changed_fields,
                        list,
                        f"changed_fields must be list: {diff_ab}",
                    )
                    self.assertGreaterEqual(
                        len(changed_fields),
                        1,
                        f"Expected len(changed_fields) >= 1 for a vs b: {diff_ab}",
                    )
                    changes = diff_ab.get("changes")
                    self.assertIsInstance(changes, list, f"changes must be list: {diff_ab}")
                    self.assertGreaterEqual(
                        len(changes),
                        1,
                        f"Expected non-empty changes list for a vs b: {diff_ab}",
                    )

                    # 5. Missing query param b -> HTTP 400
                    st_400, raw_400 = _request_raw(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/diff?a={encoded_a}",
                    )
                    self.assertEqual(
                        st_400,
                        400,
                        f"Expected 400 when query param b is missing, got {st_400}: {raw_400}",
                    )

                    # 6. Unknown snapshot ID -> HTTP 404
                    st_404, raw_404 = _request_raw(
                        conn,
                        "GET",
                        f"/api/v1/profiles/{encoded_pid}/snapshots/diff?a={encoded_a}&b=snap-nonexistent-999999",
                    )
                    self.assertEqual(
                        st_404,
                        404,
                        f"Expected 404 for unknown snapshot ID, got {st_404}: {raw_404}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_hygiene_and_snapshot_diff_endpoints(self) -> None:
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
                    st_cr, prof, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Security-Guard-Hygiene-Diff-Profile",
                            "anchor_id": "real-windows11-rtx4070-us",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(st_cr, 201, f"Profile creation failed: {prof}")
                    pid = str(prof.get("id", ""))
                    self.assertTrue(pid.startswith("prof-"), f"Unexpected profile id: {prof}")
                    encoded_pid = quote(pid, safe="")

                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid}/snapshots",
                        {"label": "security-guard-snap"},
                    )
                    self.assertEqual(st_snap, 201, f"Snapshot creation failed: {snap}")
                    snap_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(snap_id, f"Missing snapshot_id in response: {snap}")
                    encoded_sid = quote(snap_id, safe="")
                finally:
                    conn.close()

                endpoints = (
                    "/api/v1/fleet/hygiene",
                    f"/api/v1/profiles/{encoded_pid}/snapshots/diff?a={encoded_sid}&b={encoded_sid}",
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
