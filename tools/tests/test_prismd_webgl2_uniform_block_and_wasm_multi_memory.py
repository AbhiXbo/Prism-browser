# SPDX-License-Identifier: MIT OR Apache-2.0
"""Prism Browser — Live prismd WebGL2 Uniform Block Guard & Wasm Multi-Memory / FPI Audit Tests."""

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
) -> tuple[int, dict[str, str], str]:
    headers: dict[str, str] = {}
    body: str | None = None
    if payload is not None:
        body = json.dumps(payload)
        headers["Content-Type"] = "application/json"
    if extra_headers:
        headers.update(extra_headers)
    conn.request(method, path, body=body, headers=headers)
    resp = conn.getresponse()
    resp_headers = {k.lower(): v for k, v in resp.getheaders()}
    raw = resp.read().decode("utf-8", errors="replace")
    return resp.status, resp_headers, raw


def _request_json(
    conn: http.client.HTTPConnection,
    method: str,
    path: str,
    payload: dict | None = None,
    extra_headers: dict[str, str] | None = None,
) -> tuple[int, dict[str, str], dict, str]:
    status, resp_headers, raw = _request_raw(
        conn, method, path, payload=payload, extra_headers=extra_headers
    )
    data = json.loads(raw) if raw else {}
    return status, resp_headers, data, raw


def _stop_proc(proc: subprocess.Popen[str]) -> None:
    try:
        proc.terminate()
        proc.wait(timeout=5)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=5)
    finally:
        if proc.stdout is not None:
            proc.stdout.close()
        if proc.stderr is not None:
            proc.stderr.close()


class TestPrismdWebgl2UniformBlockAndWasmMultiMemory(unittest.TestCase):
    WEBGL2_UNIFORM_BLOCK_GUARD_PATH = "/api/v1/privacy/webgl2-uniform-block-guard"
    WASM_MULTI_MEMORY_FPI_AUDIT_PATH = "/api/v1/privacy/wasm-multi-memory-fpi-audit"

    def _assert_non_bool_int(self, value: object, field: str, payload: dict) -> int:
        self.assertIsInstance(value, int, f"{field} must be int: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return int(value)

    def _assert_non_bool_number(self, value: object, field: str, payload: dict) -> float:
        self.assertIsInstance(value, (int, float), f"{field} must be numeric: {payload}")
        self.assertNotIsInstance(value, bool, f"{field} must not be bool: {payload}")
        return float(value)

    def _assert_response_headers(self, headers: dict[str, str], path: str) -> None:
        self.assertEqual(
            headers.get("content-type"),
            "application/json; charset=utf-8",
            f"Expected Content-Type: application/json; charset=utf-8 on {path}, got headers: {headers}",
        )
        self.assertEqual(
            headers.get("x-prism-daemon"),
            "prismd-cpp20",
            f"Expected X-Prism-Daemon: prismd-cpp20 on {path}, got headers: {headers}",
        )

    def _create_profile(
        self,
        conn: http.client.HTTPConnection,
        name: str,
        engine_flavor: str = "chromium",
        anchor_id: str = "real-windows11-rtx4070-us",
    ) -> str:
        status, _, prof, _ = _request_json(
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

    def _assert_profile_present(
        self,
        profiles: list,
        profile_id: str,
        profile_name: str,
        payload: dict,
    ) -> dict:
        matched = [
            entry
            for entry in profiles
            if isinstance(entry, dict)
            and (
                entry.get("profile_id") == profile_id
                or entry.get("id") == profile_id
                or entry.get("profile_name") == profile_name
                or entry.get("name") == profile_name
            )
        ]
        self.assertEqual(
            len(matched),
            1,
            f"Expected newly created profile {profile_id!r} ({profile_name!r}) in profiles[]: {payload}",
        )
        return matched[0]

    def _assert_webgl2_uniform_block_profile_entry(self, entry: object) -> None:
        self.assertIsInstance(entry, dict, f"Profile entry must be dict: {entry}")
        assert isinstance(entry, dict)
        max_block_bytes = self._assert_non_bool_int(
            entry.get("webgl2_max_uniform_block_size_bytes"),
            "webgl2_max_uniform_block_size_bytes",
            entry,
        )
        self.assertGreater(
            max_block_bytes,
            0,
            f"Expected webgl2_max_uniform_block_size_bytes > 0: {entry}",
        )
        self.assertIs(
            entry.get("webgpu_compute_workgroup_invocations_clamped"),
            True,
            f"Expected webgpu_compute_workgroup_invocations_clamped == True: {entry}",
        )
        self.assertIs(
            entry.get("canvas_image_bitmap_color_space_anchored"),
            True,
            f"Expected canvas_image_bitmap_color_space_anchored == True: {entry}",
        )
        self.assertIs(
            entry.get("font_stretch_family_anchored"),
            True,
            f"Expected font_stretch_family_anchored == True: {entry}",
        )

    def _assert_webgl2_uniform_block_guard_schema(
        self, payload: dict
    ) -> tuple[int, int, float, list]:
        self.assertIsInstance(payload, dict)
        total = self._assert_non_bool_int(
            payload.get("total_profiles"),
            "total_profiles",
            payload,
        )
        self.assertGreaterEqual(total, 0)
        guarded = self._assert_non_bool_int(
            payload.get("guarded_profiles"),
            "guarded_profiles",
            payload,
        )
        self.assertGreaterEqual(guarded, 0)
        self.assertLessEqual(guarded, total)
        pct = self._assert_non_bool_number(
            payload.get("guard_pct"),
            "guard_pct",
            payload,
        )
        self.assertGreaterEqual(pct, 0.0)
        self.assertLessEqual(pct, 100.0)
        profiles = payload.get("profiles")
        self.assertIsInstance(
            profiles,
            list,
            f"profiles must be a list: {payload}",
        )
        assert isinstance(profiles, list)
        self.assertEqual(
            len(profiles),
            total,
            f"Expected len(profiles) == total_profiles ({total}): {payload}",
        )
        for entry in profiles:
            self._assert_webgl2_uniform_block_profile_entry(entry)
        return total, guarded, pct, profiles

    def _assert_wasm_multi_memory_fpi_profile_entry(self, entry: object) -> None:
        self.assertIsInstance(entry, dict, f"Profile entry must be dict: {entry}")
        assert isinstance(entry, dict)
        max_memories = self._assert_non_bool_int(
            entry.get("wasm_multi_memory_max_count"),
            "wasm_multi_memory_max_count",
            entry,
        )
        self.assertGreater(
            max_memories,
            0,
            f"Expected wasm_multi_memory_max_count > 0: {entry}",
        )
        self.assertIs(
            entry.get("tls_alps_codepoint_order_anchored"),
            True,
            f"Expected tls_alps_codepoint_order_anchored == True: {entry}",
        )
        self.assertIs(
            entry.get("fpi_shared_worker_origin_isolated"),
            True,
            f"Expected fpi_shared_worker_origin_isolated == True: {entry}",
        )
        self.assertIs(
            entry.get("fpi_speculation_rules_partitioned"),
            True,
            f"Expected fpi_speculation_rules_partitioned == True: {entry}",
        )

    def _assert_wasm_multi_memory_fpi_audit_schema(
        self, payload: dict
    ) -> tuple[int, int, float, list]:
        self.assertIsInstance(payload, dict)
        total = self._assert_non_bool_int(
            payload.get("total_profiles"),
            "total_profiles",
            payload,
        )
        self.assertGreaterEqual(total, 0)
        audited = self._assert_non_bool_int(
            payload.get("audited_profiles"),
            "audited_profiles",
            payload,
        )
        self.assertGreaterEqual(audited, 0)
        self.assertLessEqual(audited, total)
        pct = self._assert_non_bool_number(
            payload.get("audit_pct"),
            "audit_pct",
            payload,
        )
        self.assertGreaterEqual(pct, 0.0)
        self.assertLessEqual(pct, 100.0)
        profiles = payload.get("profiles")
        self.assertIsInstance(
            profiles,
            list,
            f"profiles must be a list: {payload}",
        )
        assert isinstance(profiles, list)
        self.assertEqual(
            len(profiles),
            total,
            f"Expected len(profiles) == total_profiles ({total}): {payload}",
        )
        for entry in profiles:
            self._assert_wasm_multi_memory_fpi_profile_entry(entry)
        return total, audited, pct, profiles

    def test_01_webgl2_uniform_block_guard(self) -> None:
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
                    path = self.WEBGL2_UNIFORM_BLOCK_GUARD_PATH
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        # 1. Query baseline posture on an empty fleet
                        st_empty, hdr_empty, empty_status, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET {path} response: {empty_status}",
                        )
                        self._assert_response_headers(hdr_empty, path)
                        empty_total, empty_guarded, empty_pct, empty_profiles = (
                            self._assert_webgl2_uniform_block_guard_schema(empty_status)
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_status}",
                        )
                        self.assertEqual(
                            empty_guarded,
                            0,
                            f"Expected guarded_profiles == 0 on empty fleet: {empty_status}",
                        )
                        self.assertEqual(
                            empty_profiles,
                            [],
                            f"Expected empty profiles list on empty fleet: {empty_status}",
                        )
                        self.assertAlmostEqual(
                            empty_pct,
                            100.0,
                            places=4,
                            msg=f"Expected guard_pct == 100.0 on empty fleet: {empty_status}",
                        )

                        # 2. Create a profile and verify schema, per-profile fields, and 100.0% coverage
                        profile_name = "Webgl2UniformBlockGuard-Win11-1"
                        pid = self._create_profile(
                            conn,
                            profile_name,
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, hdr_after, after_status, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET {path} response: {after_status}",
                        )
                        self._assert_response_headers(hdr_after, path)
                        after_total, after_guarded, after_pct, after_profiles = (
                            self._assert_webgl2_uniform_block_guard_schema(after_status)
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1}: {after_status}",
                        )
                        self.assertEqual(
                            after_guarded,
                            after_total,
                            f"Expected guarded_profiles == total_profiles: {after_status}",
                        )
                        self.assertAlmostEqual(
                            after_pct,
                            100.0,
                            places=4,
                            msg=f"Expected guard_pct == 100.0 after creating profile: {after_status}",
                        )
                        matched = self._assert_profile_present(
                            after_profiles, pid, profile_name, after_status
                        )
                        self._assert_webgl2_uniform_block_profile_entry(matched)
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_02_wasm_multi_memory_fpi_audit(self) -> None:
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
                    path = self.WASM_MULTI_MEMORY_FPI_AUDIT_PATH
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        # 1. Query baseline posture on an empty fleet
                        st_empty, hdr_empty, empty_report, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_empty,
                            200,
                            f"Unexpected empty GET {path} response: {empty_report}",
                        )
                        self._assert_response_headers(hdr_empty, path)
                        empty_total, empty_audited, empty_pct, empty_profiles = (
                            self._assert_wasm_multi_memory_fpi_audit_schema(empty_report)
                        )
                        self.assertEqual(
                            empty_total,
                            0,
                            f"Expected total_profiles == 0 on empty fleet: {empty_report}",
                        )
                        self.assertEqual(
                            empty_audited,
                            0,
                            f"Expected audited_profiles == 0 on empty fleet: {empty_report}",
                        )
                        self.assertEqual(
                            empty_profiles,
                            [],
                            f"Expected empty profiles list on empty fleet: {empty_report}",
                        )
                        self.assertAlmostEqual(
                            empty_pct,
                            100.0,
                            places=4,
                            msg=f"Expected audit_pct == 100.0 on empty fleet: {empty_report}",
                        )

                        # 2. Create a profile and verify schema, per-profile fields, and 100.0% coverage
                        profile_name = "WasmMultiMemoryFpiAudit-Win11-1"
                        pid = self._create_profile(
                            conn,
                            profile_name,
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_after, hdr_after, after_report, _ = _request_json(
                            conn,
                            "GET",
                            path,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_after,
                            200,
                            f"Unexpected populated GET {path} response: {after_report}",
                        )
                        self._assert_response_headers(hdr_after, path)
                        after_total, after_audited, after_pct, after_profiles = (
                            self._assert_wasm_multi_memory_fpi_audit_schema(after_report)
                        )
                        self.assertEqual(
                            after_total,
                            empty_total + 1,
                            f"Expected total_profiles == {empty_total + 1}: {after_report}",
                        )
                        self.assertEqual(
                            after_audited,
                            after_total,
                            f"Expected audited_profiles == total_profiles: {after_report}",
                        )
                        self.assertAlmostEqual(
                            after_pct,
                            100.0,
                            places=4,
                            msg=f"Expected audit_pct == 100.0 after creating profile: {after_report}",
                        )
                        matched = self._assert_profile_present(
                            after_profiles, pid, profile_name, after_report
                        )
                        self._assert_wasm_multi_memory_fpi_profile_entry(matched)
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_03_shared_profile_reflected_by_both_endpoints(self) -> None:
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
                    valid_host = {"Host": f"127.0.0.1:{port}"}
                    try:
                        profile_name = "Webgl2UniformBlockWasmMultiMemoryShared-Win11-1"
                        pid = self._create_profile(
                            conn,
                            profile_name,
                            engine_flavor="chromium",
                            anchor_id="real-windows11-rtx4070-us",
                        )

                        st_guard, hdr_guard, guard_payload, _ = _request_json(
                            conn,
                            "GET",
                            self.WEBGL2_UNIFORM_BLOCK_GUARD_PATH,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_guard,
                            200,
                            f"GET {self.WEBGL2_UNIFORM_BLOCK_GUARD_PATH} failed: {guard_payload}",
                        )
                        self._assert_response_headers(
                            hdr_guard, self.WEBGL2_UNIFORM_BLOCK_GUARD_PATH
                        )
                        g_total, g_guarded, g_pct, g_profiles = (
                            self._assert_webgl2_uniform_block_guard_schema(guard_payload)
                        )
                        self.assertGreaterEqual(g_total, 1)
                        self.assertEqual(g_guarded, g_total)
                        self.assertAlmostEqual(g_pct, 100.0, places=4)
                        self._assert_profile_present(
                            g_profiles, pid, profile_name, guard_payload
                        )

                        st_audit, hdr_audit, audit_payload, _ = _request_json(
                            conn,
                            "GET",
                            self.WASM_MULTI_MEMORY_FPI_AUDIT_PATH,
                            extra_headers=valid_host,
                        )
                        self.assertEqual(
                            st_audit,
                            200,
                            f"GET {self.WASM_MULTI_MEMORY_FPI_AUDIT_PATH} failed: {audit_payload}",
                        )
                        self._assert_response_headers(
                            hdr_audit, self.WASM_MULTI_MEMORY_FPI_AUDIT_PATH
                        )
                        a_total, a_audited, a_pct, a_profiles = (
                            self._assert_wasm_multi_memory_fpi_audit_schema(audit_payload)
                        )
                        self.assertGreaterEqual(a_total, 1)
                        self.assertEqual(a_audited, a_total)
                        self.assertAlmostEqual(a_pct, 100.0, places=4)
                        self._assert_profile_present(
                            a_profiles, pid, profile_name, audit_payload
                        )
                        self.assertEqual(g_total, a_total)
                    finally:
                        conn.close()
                finally:
                    _stop_proc(proc)

    def test_04_security_and_method_guards_on_webgl2_uniform_block_and_wasm_multi_memory_endpoints(
        self,
    ) -> None:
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

                    endpoints = (
                        self.WEBGL2_UNIFORM_BLOCK_GUARD_PATH,
                        self.WASM_MULTI_MEMORY_FPI_AUDIT_PATH,
                    )
                    for path in endpoints:
                        # Anti-DNS-rebinding: non-loopback Host header must return 403 Forbidden
                        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                        try:
                            st_host, _, raw_host = _request_raw(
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

                        # Anti-CSRF: Sec-Fetch-Site: cross-site must return 403 Forbidden
                        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                        try:
                            st_csrf, _, raw_csrf = _request_raw(
                                conn,
                                "GET",
                                path,
                                extra_headers={
                                    "Host": f"127.0.0.1:{port}",
                                    "Sec-Fetch-Site": "cross-site",
                                },
                            )
                            self.assertEqual(
                                st_csrf,
                                403,
                                f"GET {path} with Sec-Fetch-Site: cross-site returned {st_csrf}: {raw_csrf}",
                            )
                        finally:
                            conn.close()

                        # Method enforcement: POST on GET-only privacy endpoint must return 405 Method Not Allowed
                        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                        try:
                            st_post, hdr_post, raw_post = _request_raw(
                                conn,
                                "POST",
                                path,
                                payload={},
                                extra_headers={"Host": f"127.0.0.1:{port}"},
                            )
                            self.assertEqual(
                                st_post,
                                405,
                                f"POST {path} returned {st_post} (expected 405 Method Not Allowed): {raw_post}",
                            )
                            self._assert_response_headers(hdr_post, path)
                        finally:
                            conn.close()
                finally:
                    _stop_proc(proc)


if __name__ == "__main__":
    unittest.main(verbosity=2)
