# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Scorecard & Anchor OS Summary Tests."""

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


class TestPrismdScorecardAndOsSummary(unittest.TestCase):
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

    def test_01_fleet_scorecard(self) -> None:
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
                    # 1. Create profile 1 bound to "real-windows11-rtx4070-us"
                    pid1 = self._create_profile(
                        conn,
                        "Scorecard-Profile-1",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Create a snapshot for profile 1
                    encoded_pid1 = quote(pid1, safe="")
                    st_snap, snap, _ = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{encoded_pid1}/snapshots",
                        {"label": "scorecard-baseline"},
                    )
                    self.assertEqual(
                        st_snap,
                        201,
                        f"Snapshot creation failed for '{pid1}': {snap}",
                    )
                    snapshot_id = str(snap.get("snapshot_id", ""))
                    self.assertTrue(
                        snapshot_id,
                        f"Missing snapshot_id in response: {snap}",
                    )

                    # 3. Start an active relay on profile 1
                    st_start, relay_info, _ = _request_json(
                        conn,
                        "POST",
                        "/api/v1/proxies/start",
                        {
                            "profile_id": pid1,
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
                        f"Relay start failed for '{pid1}': {relay_info}",
                    )

                    # 4. Create profile 2 with an unknown anchor
                    self._create_profile(
                        conn,
                        "Scorecard-Profile-2",
                        "unknown-scorecard-anchor-999",
                    )

                    # 5. Query GET /api/v1/fleet/scorecard
                    st_card, scorecard, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/scorecard",
                    )
                    self.assertEqual(
                        st_card,
                        200,
                        f"Unexpected GET /api/v1/fleet/scorecard response: {scorecard}",
                    )
                    self.assertIsInstance(scorecard, dict)

                    total_active_profiles = self._assert_non_bool_int(
                        scorecard.get("total_active_profiles"),
                        "total_active_profiles",
                        scorecard,
                    )
                    self.assertEqual(
                        total_active_profiles,
                        2,
                        f"Expected total_active_profiles == 2: {scorecard}",
                    )

                    self._assert_non_bool_number(
                        scorecard.get("average_score"),
                        "average_score",
                        scorecard,
                    )

                    grade_distribution = scorecard.get("grade_distribution")
                    self.assertIsInstance(
                        grade_distribution,
                        dict,
                        f"grade_distribution must be dict: {scorecard}",
                    )

                    top_profiles = scorecard.get("top_profiles")
                    self.assertIsInstance(
                        top_profiles,
                        list,
                        f"top_profiles must be list: {scorecard}",
                    )
                    self.assertEqual(
                        len(top_profiles),
                        2,
                        f"Expected len(top_profiles) == 2: {scorecard}",
                    )

                    needs_attention = scorecard.get("needs_attention")
                    self.assertIsInstance(
                        needs_attention,
                        list,
                        f"needs_attention must be list: {scorecard}",
                    )
                    self.assertGreaterEqual(
                        len(needs_attention),
                        1,
                        f"Expected len(needs_attention) >= 1: {scorecard}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_os_summary(self) -> None:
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
                        "/api/v1/anchors/os-summary",
                    )
                    self.assertEqual(
                        st_summary,
                        200,
                        f"Unexpected GET /api/v1/anchors/os-summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_anchors = self._assert_non_bool_int(
                        summary.get("total_anchors"),
                        "total_anchors",
                        summary,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        150,
                        f"Expected total_anchors >= 150: {summary}",
                    )

                    os_families = summary.get("os_families")
                    self.assertIsInstance(
                        os_families,
                        list,
                        f"os_families must be list: {summary}",
                    )
                    self.assertEqual(
                        len(os_families),
                        4,
                        f"Expected len(os_families) == 4: {summary}",
                    )

                    required_keys = (
                        "os_family",
                        "anchor_count",
                        "share_pct",
                        "distinct_gpu_renderers",
                        "sample_anchor_id",
                    )
                    total_share_pct = 0.0
                    for idx, row in enumerate(os_families):
                        self.assertIsInstance(
                            row,
                            dict,
                            f"os_families[{idx}] must be dict: {summary}",
                        )
                        for key in required_keys:
                            self.assertIn(
                                key,
                                row,
                                f"Missing '{key}' in os_families[{idx}]: {row}",
                            )

                        os_family = row.get("os_family")
                        self.assertIsInstance(
                            os_family,
                            str,
                            f"os_family must be str: {row}",
                        )
                        self.assertTrue(
                            os_family,
                            f"os_family must be non-empty: {row}",
                        )

                        anchor_count = self._assert_non_bool_int(
                            row.get("anchor_count"),
                            "anchor_count",
                            row,
                        )
                        self.assertGreaterEqual(
                            anchor_count,
                            0,
                            f"anchor_count must be non-negative: {row}",
                        )

                        share_pct = self._assert_non_bool_number(
                            row.get("share_pct"),
                            "share_pct",
                            row,
                        )
                        self.assertGreaterEqual(
                            share_pct,
                            0.0,
                            f"share_pct must be non-negative: {row}",
                        )
                        total_share_pct += share_pct

                        distinct_gpu_renderers = self._assert_non_bool_int(
                            row.get("distinct_gpu_renderers"),
                            "distinct_gpu_renderers",
                            row,
                        )
                        self.assertGreaterEqual(
                            distinct_gpu_renderers,
                            0,
                            f"distinct_gpu_renderers must be non-negative: {row}",
                        )

                        sample_anchor_id = row.get("sample_anchor_id")
                        self.assertIsInstance(
                            sample_anchor_id,
                            str,
                            f"sample_anchor_id must be str: {row}",
                        )
                        self.assertTrue(
                            sample_anchor_id,
                            f"sample_anchor_id must be non-empty: {row}",
                        )

                    self.assertLessEqual(
                        abs(total_share_pct - 100.0),
                        0.5,
                        f"Expected sum(share_pct) within 0.5 of 100.0, got {total_share_pct}: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_scorecard_and_os_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/scorecard",
                    "/api/v1/anchors/os-summary",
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
