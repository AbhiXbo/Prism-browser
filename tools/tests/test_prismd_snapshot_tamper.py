# SPDX-License-Identifier: MIT OR Apache-2.0
"""Live SHA-256 tamper-detection test for prismd profile snapshots."""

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


class TestPrismdSnapshotTamper(unittest.TestCase):
    def test_snapshot_one_byte_tamper_fails_sha256_verification(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            with subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            ) as proc:
                try:
                    _wait_ready(port)
                    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                    try:
                        # 1. Create a profile
                        conn.request(
                            "POST",
                            "/api/v1/profiles",
                            body=json.dumps(
                                {
                                    "name": "Tamper-Test-Profile",
                                    "anchor_id": "windows-11-rtx4090",
                                    "engine_flavor": "chromium",
                                }
                            ),
                            headers={"Content-Type": "application/json"},
                        )
                        r_prof = conn.getresponse()
                        prof = json.loads(r_prof.read().decode("utf-8"))
                        self.assertEqual(r_prof.status, 201)
                        pid = prof["id"]

                        # 2. Create a snapshot and assert 201 + verified == True
                        label = "pre-tamper-state"
                        conn.request(
                            "POST",
                            f"/api/v1/profiles/{pid}/snapshots",
                            body=json.dumps({"label": label}),
                            headers={"Content-Type": "application/json"},
                        )
                        r_snap = conn.getresponse()
                        snap = json.loads(r_snap.read().decode("utf-8"))
                        self.assertEqual(r_snap.status, 201)
                        self.assertTrue(snap["verified"])
                        snap_id = snap["snapshot_id"]

                        # 3. Locate the snapshot JSON file under <td>/snapshots/<id>/
                        snap_dir = Path(td) / "snapshots" / pid
                        snap_files = list(snap_dir.glob("*.json"))
                        self.assertEqual(len(snap_files), 1, f"Expected 1 snapshot file in {snap_dir}")
                        snap_path = snap_files[0]
                        self.assertEqual(snap_path.name, f"{snap_id}.json")

                        # Confirm untampered listing reports verified == True
                        conn.request("GET", f"/api/v1/profiles/{pid}/snapshots")
                        r_list_before = conn.getresponse()
                        list_before = json.loads(r_list_before.read().decode("utf-8"))
                        self.assertEqual(r_list_before.status, 200)
                        self.assertEqual(list_before["count"], 1)
                        self.assertTrue(list_before["snapshots"][0]["verified"])

                        # 4. Modify exactly 1 byte in the snapshot JSON on disk
                        original = snap_path.read_bytes()
                        needle = label.encode("utf-8")
                        idx = original.find(needle)
                        self.assertNotEqual(idx, -1, "Snapshot label not found in snapshot JSON")

                        tampered = bytearray(original)
                        tampered[idx] = ord("P")  # 'pre-tamper-state' -> 'Pre-tamper-state'
                        self.assertEqual(len(tampered), len(original))
                        self.assertEqual(
                            sum(a != b for a, b in zip(original, tampered)),
                            1,
                            "Expected exactly 1 byte modified",
                        )
                        snap_path.write_bytes(bytes(tampered))

                        # 5. Query GET /api/v1/profiles/<id>/snapshots -> assert verified == False
                        conn.request("GET", f"/api/v1/profiles/{pid}/snapshots")
                        r_list_after = conn.getresponse()
                        list_after = json.loads(r_list_after.read().decode("utf-8"))
                        self.assertEqual(r_list_after.status, 200)
                        self.assertEqual(list_after["count"], 1)
                        self.assertEqual(list_after["snapshots"][0]["snapshot_id"], snap_id)
                        self.assertFalse(list_after["snapshots"][0]["verified"])
                    finally:
                        conn.close()
                finally:
                    proc.terminate()
                    proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
