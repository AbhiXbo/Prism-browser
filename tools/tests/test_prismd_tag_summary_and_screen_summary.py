# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Tag Summary & Anchor Screen Summary Tests."""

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


class TestPrismdTagSummaryAndScreenSummary(unittest.TestCase):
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

    def _set_profile_meta(
        self,
        conn: http.client.HTTPConnection,
        pid: str,
        group_name: str,
        tags_csv: str,
        notes: str = "",
    ) -> dict:
        q_pid = quote(pid, safe="")
        status, meta, _ = _request_json(
            conn,
            "POST",
            f"/api/v1/profiles/{q_pid}/meta",
            {
                "group_name": group_name,
                "tags_csv": tags_csv,
                "notes": notes,
            },
        )
        self.assertEqual(
            status,
            200,
            f"POST /api/v1/profiles/{pid}/meta failed: {meta}",
        )
        return meta

    def test_01_fleet_tag_summary(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/tag-summary on an empty fleet
                    st_empty, empty_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/tag-summary",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/tag-summary response: {empty_summary}",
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
                            empty_summary.get("tagged_profiles"),
                            "tagged_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected tagged_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("untagged_profiles"),
                            "untagged_profiles",
                            empty_summary,
                        ),
                        0,
                        f"Expected untagged_profiles == 0 on empty fleet: {empty_summary}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_summary.get("unique_tags"),
                            "unique_tags",
                            empty_summary,
                        ),
                        0,
                        f"Expected unique_tags == 0 on empty fleet: {empty_summary}",
                    )
                    empty_cov = self._assert_non_bool_number(
                        empty_summary.get("tag_coverage_pct"),
                        "tag_coverage_pct",
                        empty_summary,
                    )
                    self.assertLess(
                        abs(empty_cov - 0.0),
                        0.01,
                        f"Expected tag_coverage_pct == 0.0 on empty fleet: {empty_summary}",
                    )
                    empty_top = empty_summary.get("top_tags")
                    self.assertIsInstance(
                        empty_top,
                        list,
                        f"top_tags must be list: {empty_summary}",
                    )
                    self.assertEqual(
                        len(empty_top),
                        0,
                        f"Expected empty top_tags list on empty fleet: {empty_summary}",
                    )

                    # 2. Create 4 profiles: 3 tagged via POST /api/v1/profiles/<id>/meta, 1 untagged
                    p1 = self._create_profile(conn, "Tag-Summary-1")
                    p2 = self._create_profile(conn, "Tag-Summary-2")
                    p3 = self._create_profile(conn, "Tag-Summary-3")
                    self._create_profile(conn, "Tag-Summary-Untagged")

                    self._set_profile_meta(conn, p1, "Ops", "prod,us-east", "primary")
                    self._set_profile_meta(conn, p2, "Ops", "prod,qa", "secondary")
                    self._set_profile_meta(conn, p3, "QA", "prod,qa,canary", "canary")

                    # 3. Query GET /api/v1/fleet/tag-summary after tagging
                    st_after, after_summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/tag-summary",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/tag-summary response: {after_summary}",
                    )
                    self.assertIsInstance(after_summary, dict)

                    total_profiles = self._assert_non_bool_int(
                        after_summary.get("total_profiles"),
                        "total_profiles",
                        after_summary,
                    )
                    tagged_profiles = self._assert_non_bool_int(
                        after_summary.get("tagged_profiles"),
                        "tagged_profiles",
                        after_summary,
                    )
                    untagged_profiles = self._assert_non_bool_int(
                        after_summary.get("untagged_profiles"),
                        "untagged_profiles",
                        after_summary,
                    )
                    unique_tags = self._assert_non_bool_int(
                        after_summary.get("unique_tags"),
                        "unique_tags",
                        after_summary,
                    )
                    coverage_pct = self._assert_non_bool_number(
                        after_summary.get("tag_coverage_pct"),
                        "tag_coverage_pct",
                        after_summary,
                    )

                    self.assertEqual(
                        total_profiles,
                        4,
                        f"Expected total_profiles == 4: {after_summary}",
                    )
                    self.assertEqual(
                        tagged_profiles,
                        3,
                        f"Expected tagged_profiles == 3: {after_summary}",
                    )
                    self.assertEqual(
                        untagged_profiles,
                        1,
                        f"Expected untagged_profiles == 1: {after_summary}",
                    )
                    self.assertEqual(
                        tagged_profiles + untagged_profiles,
                        total_profiles,
                        f"Expected tagged_profiles + untagged_profiles == total_profiles: {after_summary}",
                    )
                    self.assertEqual(
                        unique_tags,
                        4,
                        f"Expected unique_tags == 4 (prod, qa, us-east, canary): {after_summary}",
                    )
                    self.assertLess(
                        abs(coverage_pct - 75.0),
                        0.05,
                        f"Expected tag_coverage_pct near 75.0: {after_summary}",
                    )

                    top_tags = after_summary.get("top_tags")
                    self.assertIsInstance(
                        top_tags,
                        list,
                        f"top_tags must be list: {after_summary}",
                    )
                    self.assertEqual(
                        len(top_tags),
                        4,
                        f"Expected 4 entries in top_tags: {after_summary}",
                    )

                    tag_counts: dict[str, int] = {}
                    ordered_counts: list[int] = []
                    for entry in top_tags:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"top_tags element must be dict: {after_summary}",
                        )
                        tag_name = entry.get("tag") if "tag" in entry else entry.get("name")
                        self.assertIsInstance(
                            tag_name,
                            str,
                            f"top_tags[] tag label must be str: {entry}",
                        )
                        self.assertTrue(
                            tag_name.strip(),
                            f"top_tags[] tag label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "top_tags[].count",
                            after_summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"top_tags[].count must be >= 1: {entry}",
                        )
                        if "percentage" in entry:
                            pct = self._assert_non_bool_number(
                                entry.get("percentage"),
                                "top_tags[].percentage",
                                after_summary,
                            )
                            self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                            self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        tag_counts[tag_name] = count
                        ordered_counts.append(count)

                    self.assertEqual(
                        tag_counts,
                        {"prod": 3, "qa": 2, "us-east": 1, "canary": 1},
                        f"Unexpected tag counts in top_tags: {after_summary}",
                    )
                    self.assertEqual(
                        ordered_counts,
                        sorted(ordered_counts, reverse=True),
                        f"Expected top_tags sorted descending by count: {after_summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_screen_summary(self) -> None:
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
                    st, summary, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/screen-summary",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/anchors/screen-summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_anchors = self._assert_non_bool_int(
                        summary.get("total_anchors"),
                        "total_anchors",
                        summary,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        170,
                        f"Expected total_anchors >= 170: {summary}",
                    )

                    unique_resolutions = self._assert_non_bool_int(
                        summary.get("unique_resolutions"),
                        "unique_resolutions",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_resolutions,
                        1,
                        f"Expected unique_resolutions >= 1: {summary}",
                    )

                    unique_dprs = self._assert_non_bool_int(
                        summary.get("unique_dprs"),
                        "unique_dprs",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_dprs,
                        1,
                        f"Expected unique_dprs >= 1: {summary}",
                    )

                    by_resolution = summary.get("by_resolution")
                    self.assertIsInstance(
                        by_resolution,
                        list,
                        f"by_resolution must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_resolution),
                        0,
                        f"Expected non-empty by_resolution array: {summary}",
                    )
                    self.assertEqual(
                        len(by_resolution),
                        unique_resolutions,
                        f"Expected len(by_resolution) == unique_resolutions ({unique_resolutions}): {summary}",
                    )

                    resolution_count_sum = 0
                    for entry in by_resolution:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_resolution element must be dict: {summary}",
                        )
                        label = (
                            entry.get("label")
                            if "label" in entry
                            else (
                                entry.get("resolution")
                                if "resolution" in entry
                                else entry.get("name")
                            )
                        )
                        self.assertIsInstance(
                            label,
                            str,
                            f"by_resolution[] label must be str: {entry}",
                        )
                        self.assertTrue(
                            label.strip(),
                            f"by_resolution[] label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_resolution[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_resolution[].count must be >= 1: {entry}",
                        )
                        if "percentage" in entry:
                            pct = self._assert_non_bool_number(
                                entry.get("percentage"),
                                "by_resolution[].percentage",
                                summary,
                            )
                            self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                            self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        resolution_count_sum += count

                    self.assertEqual(
                        resolution_count_sum,
                        total_anchors,
                        f"Expected sum(by_resolution[].count) == total_anchors ({total_anchors}), got {resolution_count_sum}: {summary}",
                    )

                    by_dpr = summary.get("by_dpr")
                    self.assertIsInstance(
                        by_dpr,
                        list,
                        f"by_dpr must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_dpr),
                        0,
                        f"Expected non-empty by_dpr array: {summary}",
                    )
                    self.assertEqual(
                        len(by_dpr),
                        unique_dprs,
                        f"Expected len(by_dpr) == unique_dprs ({unique_dprs}): {summary}",
                    )

                    dpr_count_sum = 0
                    for entry in by_dpr:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_dpr element must be dict: {summary}",
                        )
                        label = entry.get("label") if "label" in entry else (entry.get("dpr") if "dpr" in entry else entry.get("name"))
                        if isinstance(label, str):
                            self.assertTrue(
                                label.strip(),
                                f"by_dpr[] label must be non-empty: {entry}",
                            )
                        else:
                            dpr_val = self._assert_non_bool_number(
                                label,
                                "by_dpr[].dpr",
                                summary,
                            )
                            self.assertGreater(
                                dpr_val,
                                0.0,
                                f"by_dpr[].dpr must be > 0: {entry}",
                            )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_dpr[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_dpr[].count must be >= 1: {entry}",
                        )
                        if "percentage" in entry:
                            pct = self._assert_non_bool_number(
                                entry.get("percentage"),
                                "by_dpr[].percentage",
                                summary,
                            )
                            self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                            self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        dpr_count_sum += count

                    self.assertEqual(
                        dpr_count_sum,
                        total_anchors,
                        f"Expected sum(by_dpr[].count) == total_anchors ({total_anchors}), got {dpr_count_sum}: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_tag_summary_and_screen_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/tag-summary",
                    "/api/v1/anchors/screen-summary",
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
