# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Engine Distribution & Anchor Locale Summary Tests."""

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


class TestPrismdEngineDistributionAndLocaleSummary(unittest.TestCase):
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
        self.assertEqual(
            prof.get("engine_flavor"),
            engine_flavor,
            f"Unexpected engine_flavor for '{name}': {prof}",
        )
        return pid

    def test_01_fleet_engine_distribution(self) -> None:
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
                    # 1. Query GET /api/v1/fleet/engine-distribution on an empty fleet
                    st_empty, empty_dist, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/engine-distribution",
                    )
                    self.assertEqual(
                        st_empty,
                        200,
                        f"Unexpected empty GET /api/v1/fleet/engine-distribution response: {empty_dist}",
                    )
                    self.assertIsInstance(empty_dist, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("total_profiles"),
                            "total_profiles",
                            empty_dist,
                        ),
                        0,
                        f"Expected total_profiles == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("unique_engines"),
                            "unique_engines",
                            empty_dist,
                        ),
                        0,
                        f"Expected unique_engines == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("chromium_count"),
                            "chromium_count",
                            empty_dist,
                        ),
                        0,
                        f"Expected chromium_count == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            empty_dist.get("gecko_count"),
                            "gecko_count",
                            empty_dist,
                        ),
                        0,
                        f"Expected gecko_count == 0 on empty fleet: {empty_dist}",
                    )
                    self.assertIsInstance(
                        empty_dist.get("dominant_engine"),
                        str,
                        f"dominant_engine must be str: {empty_dist}",
                    )
                    self.assertEqual(
                        empty_dist.get("dominant_engine"),
                        "none",
                        f"Expected dominant_engine == 'none' on empty fleet: {empty_dist}",
                    )
                    empty_by_engine = empty_dist.get("by_engine")
                    self.assertIsInstance(
                        empty_by_engine,
                        list,
                        f"by_engine must be list: {empty_dist}",
                    )
                    self.assertEqual(
                        len(empty_by_engine),
                        0,
                        f"Expected empty by_engine list on empty fleet: {empty_dist}",
                    )

                    # 2. Create 3 profiles: 2 chromium, 1 gecko
                    self._create_profile(conn, "Engine-Dist-Chromium-1", engine_flavor="chromium")
                    self._create_profile(conn, "Engine-Dist-Chromium-2", engine_flavor="chromium")
                    self._create_profile(conn, "Engine-Dist-Gecko-1", engine_flavor="gecko")

                    # 3. Query GET /api/v1/fleet/engine-distribution after creating profiles
                    st_after, after_dist, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/engine-distribution",
                    )
                    self.assertEqual(
                        st_after,
                        200,
                        f"Unexpected GET /api/v1/fleet/engine-distribution response: {after_dist}",
                    )
                    self.assertIsInstance(after_dist, dict)

                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_dist.get("total_profiles"),
                            "total_profiles",
                            after_dist,
                        ),
                        3,
                        f"Expected total_profiles == 3: {after_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_dist.get("unique_engines"),
                            "unique_engines",
                            after_dist,
                        ),
                        2,
                        f"Expected unique_engines == 2: {after_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_dist.get("chromium_count"),
                            "chromium_count",
                            after_dist,
                        ),
                        2,
                        f"Expected chromium_count == 2: {after_dist}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            after_dist.get("gecko_count"),
                            "gecko_count",
                            after_dist,
                        ),
                        1,
                        f"Expected gecko_count == 1: {after_dist}",
                    )
                    self.assertEqual(
                        after_dist.get("dominant_engine"),
                        "chromium",
                        f"Expected dominant_engine == 'chromium': {after_dist}",
                    )

                    by_engine = after_dist.get("by_engine")
                    self.assertIsInstance(
                        by_engine,
                        list,
                        f"by_engine must be list: {after_dist}",
                    )
                    self.assertEqual(
                        len(by_engine),
                        2,
                        f"Expected 2 engine buckets (chromium, gecko): {after_dist}",
                    )

                    bucket_map: dict[str, dict] = {}
                    total_bucket_count = 0
                    for entry in by_engine:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_engine element must be dict: {after_dist}",
                        )
                        engine = entry.get("engine")
                        self.assertIsInstance(
                            engine,
                            str,
                            f"by_engine[].engine must be str: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_engine[].count",
                            after_dist,
                        )
                        pct = self._assert_non_bool_number(
                            entry.get("percentage"),
                            "by_engine[].percentage",
                            after_dist,
                        )
                        self.assertGreaterEqual(
                            pct,
                            0.0,
                            f"by_engine[].percentage must be >= 0: {entry}",
                        )
                        self.assertLessEqual(
                            pct,
                            100.0,
                            f"by_engine[].percentage must be <= 100: {entry}",
                        )
                        bucket_map[engine] = entry
                        total_bucket_count += count

                    self.assertEqual(
                        set(bucket_map.keys()),
                        {"chromium", "gecko"},
                        f"Unexpected engines in by_engine: {after_dist}",
                    )
                    self.assertEqual(
                        bucket_map["chromium"]["count"],
                        2,
                        f"Expected chromium count == 2: {after_dist}",
                    )
                    self.assertLess(
                        abs(float(bucket_map["chromium"]["percentage"]) - (200.0 / 3.0)),
                        0.02,
                        f"Expected chromium percentage near 66.67: {bucket_map['chromium']}",
                    )
                    self.assertEqual(
                        bucket_map["gecko"]["count"],
                        1,
                        f"Expected gecko count == 1: {after_dist}",
                    )
                    self.assertLess(
                        abs(float(bucket_map["gecko"]["percentage"]) - (100.0 / 3.0)),
                        0.02,
                        f"Expected gecko percentage near 33.33: {bucket_map['gecko']}",
                    )
                    self.assertEqual(
                        total_bucket_count,
                        3,
                        f"Expected sum(by_engine[].count) == 3: {after_dist}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchors_locale_summary(self) -> None:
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
                        "/api/v1/anchors/locale-summary",
                    )
                    self.assertEqual(
                        st,
                        200,
                        f"Unexpected GET /api/v1/anchors/locale-summary response: {summary}",
                    )
                    self.assertIsInstance(summary, dict)

                    total_anchors = self._assert_non_bool_int(
                        summary.get("total_anchors"),
                        "total_anchors",
                        summary,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        166,
                        f"Expected total_anchors >= 166: {summary}",
                    )

                    unique_locales = self._assert_non_bool_int(
                        summary.get("unique_locales"),
                        "unique_locales",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_locales,
                        1,
                        f"Expected unique_locales >= 1: {summary}",
                    )

                    unique_timezones = self._assert_non_bool_int(
                        summary.get("unique_timezones"),
                        "unique_timezones",
                        summary,
                    )
                    self.assertGreaterEqual(
                        unique_timezones,
                        1,
                        f"Expected unique_timezones >= 1: {summary}",
                    )

                    by_locale = summary.get("by_locale")
                    self.assertIsInstance(
                        by_locale,
                        list,
                        f"by_locale must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_locale),
                        0,
                        f"Expected non-empty by_locale array: {summary}",
                    )
                    self.assertEqual(
                        len(by_locale),
                        unique_locales,
                        f"Expected len(by_locale) == unique_locales ({unique_locales}): {summary}",
                    )

                    locale_count_sum = 0
                    for entry in by_locale:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_locale element must be dict: {summary}",
                        )
                        label = entry.get("locale") if "locale" in entry else entry.get("name")
                        self.assertIsInstance(
                            label,
                            str,
                            f"by_locale[] label must be str: {entry}",
                        )
                        self.assertTrue(
                            label.strip(),
                            f"by_locale[] label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_locale[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_locale[].count must be >= 1: {entry}",
                        )
                        if "percentage" in entry:
                            pct = self._assert_non_bool_number(
                                entry.get("percentage"),
                                "by_locale[].percentage",
                                summary,
                            )
                            self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                            self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        locale_count_sum += count

                    self.assertEqual(
                        locale_count_sum,
                        total_anchors,
                        f"Expected sum(by_locale[].count) == total_anchors ({total_anchors}), got {locale_count_sum}: {summary}",
                    )

                    by_timezone = summary.get("by_timezone")
                    self.assertIsInstance(
                        by_timezone,
                        list,
                        f"by_timezone must be list: {summary}",
                    )
                    self.assertGreater(
                        len(by_timezone),
                        0,
                        f"Expected non-empty by_timezone array: {summary}",
                    )
                    self.assertEqual(
                        len(by_timezone),
                        unique_timezones,
                        f"Expected len(by_timezone) == unique_timezones ({unique_timezones}): {summary}",
                    )

                    timezone_count_sum = 0
                    for entry in by_timezone:
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"by_timezone element must be dict: {summary}",
                        )
                        label = entry.get("timezone") if "timezone" in entry else entry.get("name")
                        self.assertIsInstance(
                            label,
                            str,
                            f"by_timezone[] label must be str: {entry}",
                        )
                        self.assertTrue(
                            label.strip(),
                            f"by_timezone[] label must be non-empty: {entry}",
                        )
                        count = self._assert_non_bool_int(
                            entry.get("count"),
                            "by_timezone[].count",
                            summary,
                        )
                        self.assertGreaterEqual(
                            count,
                            1,
                            f"by_timezone[].count must be >= 1: {entry}",
                        )
                        if "percentage" in entry:
                            pct = self._assert_non_bool_number(
                                entry.get("percentage"),
                                "by_timezone[].percentage",
                                summary,
                            )
                            self.assertGreaterEqual(pct, 0.0, f"Invalid percentage: {entry}")
                            self.assertLessEqual(pct, 100.0, f"Invalid percentage: {entry}")
                        timezone_count_sum += count

                    self.assertEqual(
                        timezone_count_sum,
                        total_anchors,
                        f"Expected sum(by_timezone[].count) == total_anchors ({total_anchors}), got {timezone_count_sum}: {summary}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_engine_distribution_and_locale_summary_endpoints(self) -> None:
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
                    "/api/v1/fleet/engine-distribution",
                    "/api/v1/anchors/locale-summary",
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
