# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd Fleet Inventory & Anchor Diversity Tests."""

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


class TestPrismdInventoryAndDiversity(unittest.TestCase):
    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_float(self, value: object, field: str, payload: dict) -> float:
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
            f"Snapshot '{label}' creation for '{profile_id}' failed: {snap}",
        )
        sid = str(snap.get("snapshot_id", ""))
        self.assertTrue(
            sid,
            f"Missing snapshot_id for '{label}': {snap}",
        )
        return sid

    def _start_proxy_relay(
        self,
        conn: http.client.HTTPConnection,
        profile_id: str,
    ) -> dict:
        status, relay_info, _ = _request_json(
            conn,
            "POST",
            "/api/v1/proxies/start",
            {
                "profile_id": profile_id,
                "upstream_scheme": "http",
                "upstream_host": "127.0.0.1",
                "upstream_port": 18080,
                "username": "relay-user",
                "password": "relay-secret",
            },
        )
        self.assertEqual(
            status,
            201,
            f"Proxy relay start for '{profile_id}' failed: {relay_info}",
        )
        return relay_info

    def test_01_fleet_inventory(self) -> None:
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
                    # 1. Create 2 profiles bound to real-windows11-rtx4070-us
                    pid1 = self._create_profile(
                        conn,
                        "Inventory-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    pid2 = self._create_profile(
                        conn,
                        "Inventory-Profile-2",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Create 1 snapshot and start 1 proxy relay on profile 1
                    self._create_snapshot(conn, pid1, "inventory-snap-1")
                    self._start_proxy_relay(conn, pid1)

                    # 3. Query GET /api/v1/fleet/inventory
                    st_inv, inventory, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/fleet/inventory",
                    )
                    self.assertEqual(
                        st_inv,
                        200,
                        f"Unexpected GET /api/v1/fleet/inventory response: {inventory}",
                    )
                    self.assertIsInstance(inventory, dict)

                    total_active_profiles = self._assert_non_bool_int(
                        inventory.get("total_active_profiles"),
                        "total_active_profiles",
                        inventory,
                    )
                    self.assertEqual(
                        total_active_profiles,
                        2,
                        f"Expected total_active_profiles == 2: {inventory}",
                    )

                    total_snapshots = self._assert_non_bool_int(
                        inventory.get("total_snapshots"),
                        "total_snapshots",
                        inventory,
                    )
                    self.assertEqual(
                        total_snapshots,
                        1,
                        f"Expected total_snapshots == 1: {inventory}",
                    )

                    total_active_relays = self._assert_non_bool_int(
                        inventory.get("total_active_relays"),
                        "total_active_relays",
                        inventory,
                    )
                    self.assertEqual(
                        total_active_relays,
                        1,
                        f"Expected total_active_relays == 1: {inventory}",
                    )

                    total_anchors = self._assert_non_bool_int(
                        inventory.get("total_anchors"),
                        "total_anchors",
                        inventory,
                    )
                    self.assertGreaterEqual(
                        total_anchors,
                        100,
                        f"Expected total_anchors >= 100: {inventory}",
                    )

                    items = inventory.get("items")
                    self.assertIsInstance(
                        items,
                        list,
                        f"items must be list: {inventory}",
                    )
                    self.assertEqual(
                        len(items),
                        2,
                        f"Expected 2 inventory items: {inventory}",
                    )

                    items_by_id: dict[str, dict] = {}
                    for entry in items:
                        self.assertIsInstance(entry, dict, f"item must be dict: {inventory}")
                        entry_pid = str(entry.get("profile_id") or entry.get("id") or "")
                        self.assertTrue(entry_pid, f"Missing profile id in item: {entry}")
                        items_by_id[entry_pid] = entry

                    self.assertIn(pid1, items_by_id, f"Missing {pid1} in items: {inventory}")
                    self.assertIn(pid2, items_by_id, f"Missing {pid2} in items: {inventory}")

                    item1 = items_by_id[pid1]
                    self.assertIs(
                        item1.get("anchor_valid"),
                        True,
                        f"Expected anchor_valid is True for {pid1}: {item1}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            item1.get("snapshot_count"),
                            "snapshot_count",
                            item1,
                        ),
                        1,
                        f"Expected snapshot_count == 1 for {pid1}: {item1}",
                    )
                    self.assertIs(
                        item1.get("relay_active"),
                        True,
                        f"Expected relay_active is True for {pid1}: {item1}",
                    )

                    item2 = items_by_id[pid2]
                    self.assertIs(
                        item2.get("anchor_valid"),
                        True,
                        f"Expected anchor_valid is True for {pid2}: {item2}",
                    )
                    self.assertEqual(
                        self._assert_non_bool_int(
                            item2.get("snapshot_count"),
                            "snapshot_count",
                            item2,
                        ),
                        0,
                        f"Expected snapshot_count == 0 for {pid2}: {item2}",
                    )
                    self.assertIs(
                        item2.get("relay_active"),
                        False,
                        f"Expected relay_active is False for {pid2}: {item2}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_02_anchor_diversity(self) -> None:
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
                    # 1. Create 2 profiles sharing real-windows11-rtx4070-us
                    self._create_profile(
                        conn,
                        "Diversity-Profile-1",
                        "real-windows11-rtx4070-us",
                    )
                    self._create_profile(
                        conn,
                        "Diversity-Profile-2",
                        "real-windows11-rtx4070-us",
                    )

                    # 2. Query GET /api/v1/anchors/diversity
                    st_div, diversity, _ = _request_json(
                        conn,
                        "GET",
                        "/api/v1/anchors/diversity",
                    )
                    self.assertEqual(
                        st_div,
                        200,
                        f"Unexpected GET /api/v1/anchors/diversity response: {diversity}",
                    )
                    self.assertIsInstance(diversity, dict)

                    active_profiles = self._assert_non_bool_int(
                        diversity.get("active_profiles"),
                        "active_profiles",
                        diversity,
                    )
                    self.assertEqual(
                        active_profiles,
                        2,
                        f"Expected active_profiles == 2: {diversity}",
                    )

                    distinct_anchors_used = self._assert_non_bool_int(
                        diversity.get("distinct_anchors_used"),
                        "distinct_anchors_used",
                        diversity,
                    )
                    self.assertEqual(
                        distinct_anchors_used,
                        1,
                        f"Expected distinct_anchors_used == 1: {diversity}",
                    )

                    max_profiles_on_same_anchor = self._assert_non_bool_int(
                        diversity.get("max_profiles_on_same_anchor"),
                        "max_profiles_on_same_anchor",
                        diversity,
                    )
                    self.assertEqual(
                        max_profiles_on_same_anchor,
                        2,
                        f"Expected max_profiles_on_same_anchor == 2: {diversity}",
                    )

                    self.assertIs(
                        diversity.get("collisions_detected"),
                        True,
                        f"Expected collisions_detected is True: {diversity}",
                    )

                    diversity_ratio = self._assert_non_bool_float(
                        diversity.get("diversity_ratio"),
                        "diversity_ratio",
                        diversity,
                    )
                    self.assertLess(
                        abs(diversity_ratio - 0.5),
                        0.01,
                        f"Expected diversity_ratio ~= 0.5: {diversity}",
                    )

                    overused_anchors = diversity.get("overused_anchors")
                    self.assertIsInstance(
                        overused_anchors,
                        list,
                        f"overused_anchors must be list: {diversity}",
                    )
                    overused_ids = {
                        entry.get("anchor_id") if isinstance(entry, dict) else entry
                        for entry in overused_anchors
                    }
                    self.assertIn(
                        "real-windows11-rtx4070-us",
                        overused_ids,
                        f"Expected 'real-windows11-rtx4070-us' in overused_anchors: {diversity}",
                    )
                finally:
                    conn.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

    def test_03_security_guards_on_inventory_and_diversity_endpoints(self) -> None:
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
                    "/api/v1/fleet/inventory",
                    "/api/v1/anchors/diversity",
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
