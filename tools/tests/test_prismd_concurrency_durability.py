# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Concurrent load & crash-safe atomic durability tests for `prismd`."""

from __future__ import annotations

import http.client
import json
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path
from typing import Any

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


def _http_json(
    port: int,
    method: str,
    path: str,
    payload: dict[str, Any] | None = None,
    timeout: float = 10.0,
) -> tuple[int, dict[str, Any]]:
    conn = http.client.HTTPConnection("127.0.0.1", port, timeout=timeout)
    try:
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
    finally:
        conn.close()


def _stop_proc(proc: subprocess.Popen[str]) -> None:
    try:
        proc.terminate()
        proc.wait(timeout=5)
    finally:
        if proc.stdout is not None:
            proc.stdout.close()
        if proc.stderr is not None:
            proc.stderr.close()


class TestPrismdConcurrencyDurability(unittest.TestCase):
    def test_concurrent_workers_and_restart_durability(self) -> None:
        self.assertTrue(PRISMD.is_file(), f"daemon/prismd binary missing at {PRISMD}")

        num_workers = 8
        profiles_per_worker = 2
        expected_total = num_workers * profiles_per_worker

        created_profiles: dict[str, str] = {}
        vault_results: list[dict[str, Any]] = []
        errors: list[BaseException] = []
        state_lock = threading.Lock()
        start_barrier = threading.Barrier(num_workers)

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as data_dir:
            # Phase 1: Start prismd and execute 8 concurrent worker threads
            port1 = _free_port()
            proc1 = subprocess.Popen(
                [
                    str(PRISMD),
                    "--host",
                    "127.0.0.1",
                    "--port",
                    str(port1),
                    "--data-dir",
                    data_dir,
                ],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port1)

                def worker(worker_id: int) -> None:
                    try:
                        start_barrier.wait(timeout=10.0)

                        # 1. Health check
                        status_h, health = _http_json(port1, "GET", "/api/v1/health")
                        if status_h != 200:
                            raise AssertionError(
                                f"worker {worker_id}: health status {status_h}: {health}"
                            )
                        if health.get("daemon") != "prismd-cpp20":
                            raise AssertionError(
                                f"worker {worker_id}: unexpected daemon {health}"
                            )

                        # 2. Create 2 profiles
                        local_created: dict[str, str] = {}
                        for idx in range(profiles_per_worker):
                            name = f"Concurrent-W{worker_id:02d}-P{idx}"
                            flavor = "chromium" if (worker_id + idx) % 2 == 0 else "gecko"
                            anchor = (
                                "windows-11-rtx5090"
                                if idx == 0
                                else "macos-15-m3pro"
                            )
                            status_p, prof = _http_json(
                                port1,
                                "POST",
                                "/api/v1/profiles",
                                {
                                    "name": name,
                                    "anchor_id": anchor,
                                    "engine_flavor": flavor,
                                },
                            )
                            if status_p != 201:
                                raise AssertionError(
                                    f"worker {worker_id}: create profile status {status_p}: {prof}"
                                )
                            pid = prof.get("id", "")
                            if not isinstance(pid, str) or not pid.startswith("prof-"):
                                raise AssertionError(
                                    f"worker {worker_id}: invalid profile id in {prof}"
                                )
                            local_created[pid] = name

                        # 3. Encrypt payload via AES-256-GCM vault
                        status_v, env = _http_json(
                            port1,
                            "POST",
                            "/api/v1/vault/encrypt",
                            {
                                "plaintext": f"vault-payload-worker-{worker_id}",
                                "passphrase": f"passphrase-worker-{worker_id}",
                            },
                        )
                        if status_v != 200:
                            raise AssertionError(
                                f"worker {worker_id}: vault encrypt status {status_v}: {env}"
                            )
                        if env.get("alg") != "AES-256-GCM":
                            raise AssertionError(
                                f"worker {worker_id}: unexpected vault alg {env}"
                            )

                        with state_lock:
                            created_profiles.update(local_created)
                            vault_results.append(env)
                    except BaseException as exc:  # noqa: BLE001
                        with state_lock:
                            errors.append(exc)

                threads = [
                    threading.Thread(target=worker, args=(wid,), name=f"worker-{wid}")
                    for wid in range(num_workers)
                ]
                for t in threads:
                    t.start()
                for t in threads:
                    t.join(timeout=30.0)
                    self.assertFalse(t.is_alive(), f"Thread {t.name} timed out")

                self.assertEqual(errors, [], f"Worker errors occurred: {errors!r}")
                self.assertEqual(len(created_profiles), expected_total)
                self.assertEqual(len(vault_results), num_workers)

                # Verify 16/16 profiles exist before restart
                status_ls, ls1 = _http_json(port1, "GET", "/api/v1/profiles")
                self.assertEqual(status_ls, 200)
                self.assertEqual(ls1["count"], expected_total)
                persisted_pre = {p["id"]: p["name"] for p in ls1["profiles"]}
                self.assertEqual(persisted_pre, created_profiles)

                # Verify audit ledger hash chain before restart
                status_av, av1 = _http_json(port1, "GET", "/api/v1/audit-logs/verify")
                self.assertEqual(status_av, 200, f"Audit verify failed: {av1}")
                self.assertTrue(av1.get("chain_valid"), f"chain_valid false: {av1}")
            finally:
                _stop_proc(proc1)

            # Phase 2: Restart prismd against the same data_dir and verify durability
            port2 = _free_port()
            proc2 = subprocess.Popen(
                [
                    str(PRISMD),
                    "--host",
                    "127.0.0.1",
                    "--port",
                    str(port2),
                    "--data-dir",
                    data_dir,
                ],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            try:
                _wait_ready(port2)

                status_ls2, ls2 = _http_json(port2, "GET", "/api/v1/profiles")
                self.assertEqual(status_ls2, 200)
                self.assertEqual(ls2["count"], expected_total)
                persisted_post = {p["id"]: p["name"] for p in ls2["profiles"]}
                self.assertEqual(persisted_post, created_profiles)

                status_av2, av2 = _http_json(port2, "GET", "/api/v1/audit-logs/verify")
                self.assertEqual(status_av2, 200, f"Post-restart audit verify failed: {av2}")
                self.assertTrue(av2.get("chain_valid"), f"Post-restart chain_valid false: {av2}")
            finally:
                _stop_proc(proc2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
