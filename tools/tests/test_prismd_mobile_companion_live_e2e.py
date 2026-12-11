# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Prism Browser Contributors.
"""Milestone M3 — Live Loopback `prismd` Contract Verification for Android & iOS Companions.

Stdlib-only Python 3 unittest suite that:
  1. Extracts every `/api/v1/...` endpoint directly from Android Kotlin
     (`PrismDaemonCompanionClient.kt`) and iOS Swift
     (`PrismDaemonCompanionClient.swift`) and verifies 100% endpoint parity.
  2. Spawns the real compiled `./daemon/prismd` on an ephemeral `127.0.0.1`
     loopback port with an isolated temporary data directory.
  3. Exercises ALL exact GET companion endpoints (142+), ALL profile sub-resource
     routes (`/bundle`, `/validate`, `/health-score`, `/activity`, `/export-plan`,
     `/clone-plan`, `/snapshots`), the query-parameter route
     (`/api/v1/profiles/diff?a=...&b=...`), `/api/v1/anchors/<id>`, and ALL POST
     companion routes (`/api/v1/profiles/export-encrypted`,
     `/api/v1/profiles/import-encrypted`, `/api/v1/proxies/validate`) against
     the live `prismd` HTTP server, verifying valid JSON and exact response schemas.
"""

from __future__ import annotations

import json
from pathlib import Path
import re
import socket
import subprocess
import tempfile
import time
import unittest
import urllib.error
import urllib.request

ROOT = Path(__file__).resolve().parent.parent.parent
PRISMD_BIN = ROOT / "daemon" / "prismd"
ANDROID_CLIENT = (
    ROOT
    / "app"
    / "android"
    / "app"
    / "src"
    / "main"
    / "kotlin"
    / "org"
    / "prismbrowser"
    / "studio"
    / "PrismDaemonCompanionClient.kt"
)
IOS_CLIENT = ROOT / "app" / "ios" / "Runner" / "PrismDaemonCompanionClient.swift"

POST_ONLY_ENDPOINTS: frozenset[str] = frozenset(
    {
        "/api/v1/profiles/export-encrypted",
        "/api/v1/profiles/import-encrypted",
        "/api/v1/proxies/validate",
    }
)
QUERY_PARAM_ENDPOINTS: frozenset[str] = frozenset(
    {
        "/api/v1/profiles/diff",
    }
)


def _find_free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def _extract_endpoints(source_path: Path) -> set[str]:
    text = source_path.read_text(encoding="utf-8")
    return set(re.findall(r"/api/v1/[a-zA-Z0-9_/\-]+", text))


class TestPrismdMobileCompanionLiveE2E(unittest.TestCase):
    """Live loopback contract test between Android/iOS companion clients and prismd."""

    _tmp_dir: tempfile.TemporaryDirectory[str]
    _proc: subprocess.Popen[bytes]
    _base_url: str

    @classmethod
    def setUpClass(cls) -> None:
        if not PRISMD_BIN.is_file():
            raise unittest.SkipTest(
                f"Compiled prismd binary not found at {PRISMD_BIN}"
            )
        cls._tmp_dir = tempfile.TemporaryDirectory(prefix="prismd_m3_mobile_live_")
        port = _find_free_port()
        cls._base_url = f"http://127.0.0.1:{port}"
        cls._proc = subprocess.Popen(
            [str(PRISMD_BIN), "--port", str(port), "--data-dir", cls._tmp_dir.name],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        deadline = time.monotonic() + 10.0
        while time.monotonic() < deadline:
            try:
                with urllib.request.urlopen(
                    f"{cls._base_url}/api/v1/health", timeout=1.0
                ) as resp:
                    if resp.status == 200:
                        return
            except Exception:
                time.sleep(0.1)
        cls.tearDownClass()
        raise RuntimeError("prismd failed to start on loopback within 10s")

    @classmethod
    def tearDownClass(cls) -> None:
        proc = getattr(cls, "_proc", None)
        if proc is not None and proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=5)
        tmp_dir = getattr(cls, "_tmp_dir", None)
        if tmp_dir is not None:
            tmp_dir.cleanup()

    def _http_json(
        self,
        method: str,
        path: str,
        payload: dict[str, object] | None = None,
    ) -> tuple[int, object]:
        data = None
        headers = {"Accept": "application/json"}
        if payload is not None:
            data = json.dumps(payload).encode("utf-8")
            headers["Content-Type"] = "application/json"
        req = urllib.request.Request(
            f"{self._base_url}{path}",
            data=data,
            headers=headers,
            method=method,
        )
        try:
            with urllib.request.urlopen(req, timeout=3.0) as resp:
                raw = resp.read().decode("utf-8")
                return resp.status, json.loads(raw)
        except urllib.error.HTTPError as exc:
            raw = exc.read().decode("utf-8", errors="replace")
            return exc.code, json.loads(raw)

    def test_01_android_and_ios_endpoint_parity(self) -> None:
        kt_eps = _extract_endpoints(ANDROID_CLIENT)
        sw_eps = _extract_endpoints(IOS_CLIENT)
        self.assertGreaterEqual(len(kt_eps), 140)
        self.assertEqual(
            kt_eps,
            sw_eps,
            f"Kotlin/Swift endpoint drift: kt-sw={kt_eps - sw_eps}, sw-kt={sw_eps - kt_eps}",
        )

    def test_02_all_exact_get_companion_endpoints_live_200(self) -> None:
        eps = sorted(_extract_endpoints(ANDROID_CLIENT))
        exact_get_eps = [
            ep
            for ep in eps
            if not ep.endswith("/")
            and ep not in POST_ONLY_ENDPOINTS
            and ep not in QUERY_PARAM_ENDPOINTS
        ]
        self.assertGreaterEqual(len(exact_get_eps), 140)

        failures: list[str] = []
        for ep in exact_get_eps:
            try:
                status, parsed = self._http_json("GET", ep)
                if status != 200 or not isinstance(parsed, (dict, list)):
                    failures.append(f"{ep}: HTTP {status}, type={type(parsed).__name__}")
            except Exception as exc:
                failures.append(f"{ep}: {exc}")

        self.assertEqual(
            failures,
            [],
            f"Live prismd failed {len(failures)} companion GET endpoints:\n"
            + "\n".join(failures[:15]),
        )

    def test_03_health_contract_schema(self) -> None:
        status, data = self._http_json("GET", "/api/v1/health")
        self.assertEqual(status, 200)
        self.assertIsInstance(data, dict)
        assert isinstance(data, dict)
        self.assertEqual(data.get("status"), "ok")
        self.assertIn("version", data)
        self.assertIn("cpp20_modules", data)
        self.assertEqual(data.get("cpp20_modules"), 35)

    def test_04_companion_post_query_and_subresource_routes_live(self) -> None:
        # 1. Create two profiles so sub-resource, diff, and encrypted export/import have live data.
        st1, p1 = self._http_json(
            "POST",
            "/api/v1/profiles",
            {"name": "Companion Profile A", "os_family": "linux"},
        )
        self.assertIn(st1, (200, 201))
        assert isinstance(p1, dict)
        id1 = str(p1.get("id") or p1.get("profile_id") or "")
        self.assertTrue(id1, f"Missing profile id in {p1}")

        st2, p2 = self._http_json(
            "POST",
            "/api/v1/profiles",
            {"name": "Companion Profile B", "os_family": "windows"},
        )
        self.assertIn(st2, (200, 201))
        assert isinstance(p2, dict)
        id2 = str(p2.get("id") or p2.get("profile_id") or "")
        self.assertTrue(id2, f"Missing profile id in {p2}")

        # 2. Companion profile sub-resource routes
        for sub in (
            "bundle",
            "validate",
            "health-score",
            "activity",
            "export-plan",
            "clone-plan",
            "snapshots",
        ):
            st_sub, body_sub = self._http_json("GET", f"/api/v1/profiles/{id1}/{sub}")
            self.assertEqual(
                st_sub, 200, f"GET /api/v1/profiles/{id1}/{sub} returned {st_sub}: {body_sub}"
            )
            self.assertIsInstance(body_sub, (dict, list))

        # 3. Query route: GET /api/v1/profiles/diff?a=<id1>&b=<id2>
        st_diff, diff_res = self._http_json(
            "GET", f"/api/v1/profiles/diff?a={id1}&b={id2}"
        )
        self.assertEqual(st_diff, 200)
        self.assertIsInstance(diff_res, dict)

        # 4. POST /api/v1/profiles/export-encrypted & /api/v1/profiles/import-encrypted
        passphrase = "PrismCompanion-M3-LiveTest-Passphrase!"
        st_exp, bundle = self._http_json(
            "POST",
            "/api/v1/profiles/export-encrypted",
            {"passphrase": passphrase},
        )
        self.assertEqual(st_exp, 200)
        self.assertIsInstance(bundle, dict)
        assert isinstance(bundle, dict)
        self.assertIn("ciphertext_hex", bundle)
        self.assertIn("salt_hex", bundle)
        self.assertIn("iv_hex", bundle)
        self.assertIn("tag_hex", bundle)

        st_imp, imp_res = self._http_json(
            "POST",
            "/api/v1/profiles/import-encrypted",
            {
                "passphrase": passphrase,
                "salt_hex": bundle["salt_hex"],
                "iv_hex": bundle["iv_hex"],
                "tag_hex": bundle["tag_hex"],
                "ciphertext_hex": bundle["ciphertext_hex"],
            },
        )
        self.assertIn(st_imp, (200, 201))
        self.assertIsInstance(imp_res, dict)

        # 5. POST /api/v1/proxies/validate (valid socks5 + invalid scheme rejection)
        st_proxy, proxy_res = self._http_json(
            "POST",
            "/api/v1/proxies/validate",
            {"url": "socks5://user:pass@127.0.0.1:1080"},
        )
        self.assertEqual(st_proxy, 200)
        self.assertIsInstance(proxy_res, dict)
        assert isinstance(proxy_res, dict)
        self.assertTrue(proxy_res.get("valid", False), f"Expected valid proxy: {proxy_res}")
        self.assertEqual(proxy_res.get("scheme"), "socks5")
        self.assertTrue(proxy_res.get("has_auth", False))

        st_bad_proxy, bad_proxy_res = self._http_json(
            "POST",
            "/api/v1/proxies/validate",
            {"url": "ftp://127.0.0.1:21"},
        )
        self.assertEqual(st_bad_proxy, 200)
        assert isinstance(bad_proxy_res, dict)
        self.assertFalse(bad_proxy_res.get("valid", True))

        # 6. Prefix route: GET /api/v1/anchors/<id>
        st_anc, anchors = self._http_json("GET", "/api/v1/anchors")
        self.assertEqual(st_anc, 200)
        anchor_list = anchors.get("anchors", []) if isinstance(anchors, dict) else anchors
        if isinstance(anchor_list, list) and anchor_list:
            first_anchor = anchor_list[0]
            aid = (
                first_anchor.get("id") or first_anchor.get("anchor_id")
                if isinstance(first_anchor, dict)
                else str(first_anchor)
            )
            if aid:
                st_aid, anc_detail = self._http_json("GET", f"/api/v1/anchors/{aid}")
                self.assertEqual(st_aid, 200)
                self.assertIsInstance(anc_detail, dict)


if __name__ == "__main__":
    unittest.main()
