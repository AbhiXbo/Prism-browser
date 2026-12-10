# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Audit Digest & Anchor Platform Matrix Tests."""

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


class TestPrismdAuditDigestAndPlatformMatrix(unittest.TestCase):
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

    def test_01_fleet_audit_digest(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/audit-digest on an empty ledger/fleet
                    st_empty, empty_digest, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/audit-digest",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/audit-digest response: {empty_digest}",
                    )
                    self.assertIsInstance(empty_digest, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_digest.get("total_events"),
                            "total_events",
                            empty_digest,
                        ),
                        0,
                        f"Expected total_events == 0 on empty fleet: {empty_digest}",
                    )
                    self.assertIs(
                        empty_digest.get("chain_valid"),
                        True,
                        f"Expected chain_valid == True on empty fleet: {empty_digest}",
                    )
                    self.assertIn(
                        "latest_hash",
                        empty_digest,
                        f"Missing latest_hash on empty fleet: {empty_digest}",
                    )
                    self.assertIsInstance(
                        empty_digest.get("latest_hash"),
                        str,
                        f"latest_hash must be str on empty fleet: {empty_digest}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_digest.get("unique_actions"),
                            "unique_actions",
                            empty_digest,
                        ),
                        0,
                        f"Expected unique_actions == 0 on empty fleet: {empty_digest}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_digest.get("unique_profiles_referenced"),
                            "unique_profiles_referenced",
                            empty_digest,
                        ),
                        0,
                        f"Expected unique_profiles_referenced == 0 on empty fleet: {empty_digest}",
                    )
                    empty_avg = self._assert_non_bool_number(
                        empty_digest.get("events_per_profile_avg"),
                        "events_per_profile_avg",
                        empty_digest,
                    )
                    self.assertLess(
                        abs(empty_avg - 0.0),
                        0.01,
                        f"Expected events_per_profile_avg == 0.0 on empty fleet: {empty_digest}",
                    )

                    # 2. Create two profiles to populate audit events and profile references
                    self._create_profile(
                        conn,
                        "AuditDigest-Win11-1",
                        engine_flavor="chromium",
                        anchor_id="real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "AuditDigest-Win11-2",
                        engine_flavor="gecko",
                        anchor_id="real-windows11-rtx4070-us",
                    )

                    st_pop, pop_digest, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/audit-digest",
                    )
                    self.assertEqual(
                        st_pop,
                        200,
                        f"Unexpected populated GET /api/v1/fleet/audit-digest response: {pop_digest}",
                    )
                    self.assertIsInstance(pop_digest, dict)

                    total_events = self._assert_non_bool_int(
                        pop_digest.get("total_events"),
                        "total_events",
                        pop_digest,
                    )
                    self.assertGreaterEqual(
                        total_events,
                        2,
                        f"Expected total_events >= 2 after creating two profiles: {pop_digest}",
                    )
                    self.assertIs(
                        pop_digest.get("chain_valid"),
                        True,
                        f"Expected chain_valid == True after creating profiles: {pop_digest}",
                    )
                    latest_hash = pop_digest.get("latest_hash")
                    self.assertIsInstance(
                        latest_hash,
                        str,
                        f"latest_hash must be str after creating profiles: {pop_digest}",
                    )
                    self.assertTrue(
                        bool(latest_hash),
                        f"Expected non-empty latest_hash after creating profiles: {pop_digest}",
                    )
                    unique_actions = self._assert_non_bool_int(
                        pop_digest.get("unique_actions"),
                        "unique_actions",
                        pop_digest,
                    )
                    self.assertGreaterEqual(
                        unique_actions,
                        1,
                        f"Expected unique_actions >= 1 after creating profiles: {pop_digest}",
                    )
                    unique_profiles_referenced = self._assert_non_bool_int(
                        pop_digest.get("unique_profiles_referenced"),
                        "unique_profiles_referenced",
                        pop_digest,
                    )
                    self.assertGreaterEqual(
                        unique_profiles_referenced,
                        2,
                        f"Expected unique_profiles_referenced >= 2 after creating two profiles: {pop_digest}",
                    )
                    pop_avg = self._assert_non_bool_number(
                        pop_digest.get("events_per_profile_avg"),
                        "events_per_profile_avg",
                        pop_digest,
                    )
                    self.assertGreater(
                        pop_avg,
                        0.0,
                        f"Expected events_per_profile_avg > 0.0 after creating profiles: {pop_digest}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_platform_matrix(self) -> None:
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
                    st_matrix, matrix, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/platform-matrix",
                    )
                    self.assertEqual(
                        st_matrix,
                        200,
                        f"Unexpected GET /api/v1/anchors/platform-matrix response: {matrix}",
                    )
                    self.assertIsInstance(matrix, dict)

                    total_anchors = self._assert_non_bool_int(
                        matrix.get("total_anchors"),
                        "total_anchors",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        198,
                        f"Expected total_anchors >= 198: {matrix}",
                    )

                    unique_pairs = self._assert_non_bool_int(
                        matrix.get("unique_pairs"),
                        "unique_pairs",
                        matrix,
                    )
                    self.assertGreaterEqual(
                        unique_pairs,
                        4,
                        f"Expected unique_pairs >= 4: {matrix}",
                    )

                    cells = matrix.get("cells")
                    self.assertIsInstance(
                        cells,
                        list,
                        f"cells must be list: {matrix}",
                    )
                    self.assertEqual(
                        len(cells),
                        unique_pairs,
                        f"Expected len(cells) == unique_pairs ({unique_pairs}): {matrix}",
                    )

                    seen_pairs: set[tuple[str, str]] = set()
                    total_cell_count = 0
                    total_percentage = 0.0
                    for cell in cells:
                        self.assertIsInstance(
                            cell,
                            dict,
                            f"Each cell must be dict: {matrix}",
                        )
                        os_family = cell.get("os_family")
                        backend = cell.get("backend")
                        self.assertIsInstance(
                            os_family,
                            str,
                            f"cell.os_family must be str: {cell}",
                        )
                        self.assertTrue(
                            bool(os_family),
                            f"cell.os_family must be non-empty: {cell}",
                        )
                        self.assertIsInstance(
                            backend,
                            str,
                            f"cell.backend must be str: {cell}",
                        )
                        self.assertTrue(
                            bool(backend),
                            f"cell.backend must be non-empty: {cell}",
                        )
                        pair = (os_family, backend)
                        self.assertNotIn(
                            pair,
                            seen_pairs,
                            f"Duplicate (os_family, backend) pair {pair} in cells: {matrix}",
                        )
                        seen_pairs.add(pair)

                        count = self._assert_non_bool_int(
                            cell.get("count"),
                            "cell.count",
                            cell,
                        )
                        self.assertGreater(
                            count,
                            0,
                            f"Expected cell.count > 0: {cell}",
                        )
                        total_cell_count += count

                        pct = self._assert_non_bool_number(
                            cell.get("percentage"),
                            "cell.percentage",
                            cell,
                        )
                        self.assertGreater(
                            pct,
                            0.0,
                            f"Expected cell.percentage > 0.0: {cell}",
                        )
                        self.assertLessEqual(
                            pct,
                            100.0,
                            f"Expected cell.percentage <= 100.0: {cell}",
                        )
                        total_percentage += pct

                    self.assertEqual(
                        total_cell_count,
                        total_anchors,
                        f"Expected sum(cell.count) == total_anchors ({total_anchors}): {matrix}",
                    )
                    self.assertLess(
                        abs(total_percentage - 100.0),
                        1.0,
                        f"Expected sum(cell.percentage) ~= 100.0: {matrix}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_audit_digest_and_platform_matrix_endpoints(self) -> None:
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
                    "/api/v1/fleet/audit-digest",
                    "/api/v1/anchors/platform-matrix",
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
