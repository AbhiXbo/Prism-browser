# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Anchor Recommender & Tags Catalog Tests."""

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


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
) -> tuple[int, dict]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    raw = resp.read().decode("utf-8")
    data = json.loads(raw) if raw else {}
    return resp.status, data


class TestPrismdRecommenderAndCatalog(unittest.TestCase):
    def test_01_anchor_recommend_endpoint(self) -> None:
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
                    status, data = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/recommend?os=windows&limit=3",
                    )
                    self.assertEqual(
                        status,
                        200,
                        f"Unexpected GET /api/v1/anchors/recommend response: {data}",
                    )
                    self.assertIsInstance(data, dict)

                    count = data.get("count")
                    self.assertIsInstance(
                        count,
                        int,
                        f"count must be int: {data}",
                    )
                    self.assertNotIsInstance(
                        count,
                        bool,
                        f"count must not be bool: {data}",
                    )
                    self.assertGreaterEqual(
                        count,
                        1,
                        f"Expected count >= 1: {data}",
                    )
                    self.assertLessEqual(
                        count,
                        3,
                        f"Expected count <= 3: {data}",
                    )

                    anchors = (
                        data.get("anchors")
                        if "anchors" in data
                        else data.get("recommendations")
                    )
                    self.assertIsInstance(
                        anchors,
                        list,
                        f"Expected list of recommended anchors: {data}",
                    )
                    self.assertEqual(
                        len(anchors),
                        count,
                        f"Expected len(anchors) == count: {data}",
                    )

                    for idx, entry in enumerate(anchors):
                        self.assertIsInstance(
                            entry,
                            dict,
                            f"Anchor entry {idx} is not an object: {entry}",
                        )
                        self.assertEqual(
                            entry.get("os_family"),
                            "windows",
                            f"Anchor entry {idx} has unexpected os_family: {entry}",
                        )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_tags_catalog_endpoint(self) -> None:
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
                    st_create, prof = _request_json(
                        conn,
                        "POST",
                        "/api/v1/profiles",
                        {
                            "name": "Catalog-Test-Profile",
                            "anchor_id": "windows-11-rtx4070",
                            "engine_flavor": "chromium",
                        },
                    )
                    self.assertEqual(
                        st_create,
                        201,
                        f"Profile creation failed: {prof}",
                    )
                    pid = str(prof.get("id", ""))
                    self.assertTrue(
                        pid.startswith("prof-"),
                        f"Unexpected profile id: {prof}",
                    )
                    q_pid = quote(pid, safe="")

                    # 2. Set metadata on the profile
                    st_meta, meta = _request_json(
                        conn,
                        "POST",
                        f"/api/v1/profiles/{q_pid}/meta",
                        {
                            "group_name": "CoreQA",
                            "tags_csv": "smoke,nightly",
                        },
                    )
                    self.assertEqual(
                        st_meta,
                        200,
                        f"Setting profile metadata failed: {meta}",
                    )

                    # 3. Query tags catalog
                    st_cat, catalog = _request_json(
                        conn,
                        "GET",
                        "/api/v1/tags/catalog",
                    )
                    self.assertEqual(
                        st_cat,
                        200,
                        f"Unexpected GET /api/v1/tags/catalog response: {catalog}",
                    )
                    self.assertIsInstance(catalog, dict)

                    total_profiles_with_meta = catalog.get("total_profiles_with_meta")
                    self.assertIsInstance(
                        total_profiles_with_meta,
                        int,
                        f"total_profiles_with_meta must be int: {catalog}",
                    )
                    self.assertNotIsInstance(
                        total_profiles_with_meta,
                        bool,
                        f"total_profiles_with_meta must not be bool: {catalog}",
                    )
                    self.assertGreaterEqual(
                        total_profiles_with_meta,
                        1,
                        f"Expected total_profiles_with_meta >= 1: {catalog}",
                    )

                    group_counts = catalog.get("group_counts")
                    self.assertIsInstance(
                        group_counts,
                        dict,
                        f"group_counts must be dict: {catalog}",
                    )
                    self.assertEqual(
                        group_counts.get("CoreQA"),
                        1,
                        f"Expected group_counts['CoreQA'] == 1: {catalog}",
                    )

                    tag_counts = catalog.get("tag_counts")
                    self.assertIsInstance(
                        tag_counts,
                        dict,
                        f"tag_counts must be dict: {catalog}",
                    )
                    self.assertEqual(
                        tag_counts.get("smoke"),
                        1,
                        f"Expected tag_counts['smoke'] == 1: {catalog}",
                    )
                    self.assertEqual(
                        tag_counts.get("nightly"),
                        1,
                        f"Expected tag_counts['nightly'] == 1: {catalog}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
