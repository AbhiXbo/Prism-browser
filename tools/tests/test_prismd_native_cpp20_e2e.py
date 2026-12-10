"""Prism Browser v0.1.0-alpha.88 — Live Native C++20 `prismd` & Phase 2 E2E Suite."""

from __future__ import annotations

import ctypes
import http.client
import json
import os
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
if sys.platform == "win32":
    PRISMD = ROOT / "daemon" / "prismd.exe"
    LIB_SO = ROOT / "engine" / "ffi" / "prism_engine.dll"
elif sys.platform == "darwin":
    PRISMD = ROOT / "daemon" / "prismd"
    LIB_SO = ROOT / "engine" / "ffi" / "libprism_engine.dylib"
else:
    PRISMD = ROOT / "daemon" / "prismd"
    LIB_SO = ROOT / "engine" / "ffi" / "libprism_engine.so"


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


def _recv_exact(sock: socket.socket, n: int) -> bytes:
    buf = bytearray()
    while len(buf) < n:
        chunk = sock.recv(n - len(buf))
        if not chunk:
            raise EOFError("unexpected EOF")
        buf.extend(chunk)
    return bytes(buf)


class TestPrismNativeCpp20E2E(unittest.TestCase):
    def test_01_native_prismd_self_test_and_libprism_engine_so(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")
        self.assertTrue(LIB_SO.is_file(), "engine/ffi/libprism_engine.so missing")
        r = subprocess.run([str(PRISMD), "--self-test"], capture_output=True, text=True, check=True)
        rep = json.loads(r.stdout)
        self.assertEqual(rep["daemon"], "prismd-cpp20")
        self.assertEqual(rep["version"], "0.1.0-alpha.88")
        self.assertEqual(rep["self_test"], "PASS")
        self.assertEqual(rep["cpp20_modules"], 35)
        self.assertEqual(rep["crypto"], "AES-256-GCM")

        lib = ctypes.CDLL(str(LIB_SO))
        lib.prism_engine_module_count.restype = ctypes.c_int32
        self.assertEqual(lib.prism_engine_module_count(), 35)

        if sys.platform.startswith("linux"):
            r_nm = subprocess.run(
                ["nm", "-D", "--defined-only", str(LIB_SO)],
                capture_output=True, text=True, check=True,
            )
            c_abi_symbols = [
                line.split()[-1]
                for line in r_nm.stdout.splitlines()
                if " T " in line and line.split()[-1].startswith("prism_")
            ]
        else:
            header_text = (ROOT / "engine" / "ffi" / "prism_cabi.h").read_text(encoding="utf-8")
            declared = re.findall(r"PRISM_CABI_EXPORT\s+[^;(]+?\b(prism_[a-zA-Z0-9_]+)\s*\(", header_text)
            c_abi_symbols = [sym for sym in declared if hasattr(lib, sym)]
        self.assertEqual(
            len(c_abi_symbols),
            64,
            f"Expected 64 exported prism_* C-ABI symbols in libprism_engine.so, got {len(c_abi_symbols)}",
        )
        self.assertIn("prism_webgl2_clamp_max_uniform_block_size_bytes", c_abi_symbols)
        self.assertIn("prism_wasm_clamp_multi_memory_count", c_abi_symbols)

    def test_02_live_prismd_http_security_persistence_and_aes256gcm_vault(self) -> None:
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)

                # Anti-DNS-rebinding Host header blocked
                c.request("GET", "/api/v1/health", headers={"Host": "evil.attacker.com"})
                r = c.getresponse(); r.read()
                self.assertEqual(r.status, 403)

                # Anti-CSRF cross-site blocked
                c.request("GET", "/api/v1/health", headers={"Sec-Fetch-Site": "cross-site"})
                r = c.getresponse(); r.read()
                self.assertEqual(r.status, 403)

                # Live Health check
                c.request("GET", "/api/v1/health")
                h = json.loads(c.getresponse().read().decode())
                self.assertEqual(h["daemon"], "prismd-cpp20")
                self.assertEqual(h["version"], "0.1.0-alpha.88")
                self.assertTrue(h["native_cpp_only"])
                self.assertFalse(h["js_injection"])
                self.assertFalse(h["python_runtime_required"])
                self.assertEqual(h["cpp20_modules"], 35)

                # Create profile -> persists atomically to disk
                c.request(
                    "POST",
                    "/api/v1/profiles",
                    body=json.dumps({"name": "Win11-Real", "anchor_id": "windows-11-rtx5090", "engine_flavor": "chromium"}),
                    headers={"Content-Type": "application/json"},
                )
                r_cr = c.getresponse()
                prof = json.loads(r_cr.read().decode())
                self.assertEqual(r_cr.status, 201)
                self.assertTrue(prof["id"].startswith("prof-"))

                # OpenSSL AES-256-GCM vault encrypt / decrypt / wrong-passphrase 401
                c.request(
                    "POST",
                    "/api/v1/vault/encrypt",
                    body=json.dumps({"plaintext": "session-cookie-xyz", "passphrase": "vault-password-1"}),
                    headers={"Content-Type": "application/json"},
                )
                env = json.loads(c.getresponse().read().decode())
                self.assertEqual(env["alg"], "AES-256-GCM")

                dec_req = dict(env); dec_req["passphrase"] = "vault-password-1"
                c.request("POST", "/api/v1/vault/decrypt", body=json.dumps(dec_req), headers={"Content-Type": "application/json"})
                r_ok = c.getresponse()
                self.assertEqual(r_ok.status, 200)
                self.assertEqual(json.loads(r_ok.read().decode())["plaintext"], "session-cookie-xyz")

                bad_pw = dict(env); bad_pw["passphrase"] = "wrong-password"
                c.request("POST", "/api/v1/vault/decrypt", body=json.dumps(bad_pw), headers={"Content-Type": "application/json"})
                r_401 = c.getresponse(); r_401.read()
                self.assertEqual(r_401.status, 401)
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

            # Restart prismd -> profile must survive restart
            port2 = _free_port()
            proc2 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port2), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port2)
                c2 = http.client.HTTPConnection("127.0.0.1", port2, timeout=5)
                c2.request("GET", "/api/v1/profiles")
                ls = json.loads(c2.getresponse().read().decode())
                self.assertEqual(ls["count"], 1)
                self.assertEqual(ls["profiles"][0]["name"], "Win11-Real")
                c2.close()
            finally:
                proc2.terminate()
                proc2.wait(timeout=5)

    def test_03_locked_repo_contract_patches_and_zero_violations(self) -> None:
        self.assertTrue((ROOT / "AGENTS.md").is_file())
        self.assertTrue((ROOT / "GEMINI.md").is_file())
        self.assertTrue((ROOT / "docs/CHROMIUM_A_TO_Z_CPP_MAP.md").is_file())
        self.assertTrue((ROOT / "docs/REAL_DEVICE_FIDELITY_SPEC.md").is_file())
        self.assertTrue((ROOT / "tools/capture/prism_capture_schema.json").is_file())
        self.assertTrue((ROOT / "tools/capture/collect_device.py").is_file())
        self.assertFalse((ROOT / "app/web").exists(), "Fake web browser platform must never exist")

        r_pat = subprocess.run([sys.executable, str(ROOT / "tools/verify_patch_series.py")], capture_output=True, text=True, check=True)
        pat = json.loads(r_pat.stdout)
        self.assertEqual(pat["status"], "PASS")
        self.assertEqual(pat["summary"]["total_valid_patches"], 1665)
        self.assertEqual(pat["series"]["chromium"]["valid_patch_count"], 835)
        self.assertEqual(pat["series"]["gecko"]["valid_patch_count"], 830)
        self.assertEqual(pat["summary"]["total_missing_patches"], 0)
        self.assertEqual(pat["summary"]["total_invalid_patches"], 0)
        self.assertEqual(pat["summary"]["total_orphan_patches"], 0)

        # Scan hand-written source only: skip generated build artifacts and
        # binary payloads that legitimately embed arbitrary byte sequences
        # (e.g. Flutter SDK ships flutter_windows.dll / .dill / .pdb under
        # app/build/, app/.dart_tool/, and app/windows/flutter/ephemeral/).
        artifact_dirs = {"__pycache__", ".git"}
        artifact_prefixes = (
            "app/build",
            "app/.dart_tool",
            "app/windows/flutter/ephemeral",
            "app/linux/flutter/ephemeral",
            "app/macos/Flutter/ephemeral",
            "app/ios/Flutter/ephemeral",
        )
        binary_suffixes = {
            ".so", ".pyc", ".png", ".ico", ".gz", ".dll", ".pdb", ".dill",
            ".exe", ".dylib", ".lib", ".o", ".a", ".zip", ".jar", ".woff",
            ".woff2", ".ttf", ".otf", ".jpg", ".jpeg", ".gif", ".webp",
            ".mp4", ".pdf", ".snapshot",
        }
        bad = []
        for p in ROOT.rglob("*"):
            if not p.is_file():
                continue
            if artifact_dirs.intersection(p.parts):
                continue
            rel = p.relative_to(ROOT).as_posix()
            if any(rel == pre or rel.startswith(pre + "/") for pre in artifact_prefixes):
                continue
            if p.suffix.lower() in binary_suffixes:
                continue
            if p.name in ("prismd", "prismd.exe", "test_prismd_native_cpp20_e2e.py"):
                continue
            txt = p.read_text(encoding="utf-8", errors="ignore").lower()
            for term in ("widevine", "agpl", "addscripttoevaluateonnewdocument", "stealth_extension.py"):
                if term in txt:
                    bad.append((str(p.relative_to(ROOT)), term))
        self.assertEqual(bad, [], msg=f"Compliance violations found: {bad}")

    def test_04_live_socks5_rfc1929_proxy_relay_tunnel(self) -> None:
        # 1. Start local TCP echo target
        echo_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        echo_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        echo_srv.bind(("127.0.0.1", 0))
        echo_srv.listen(4)
        echo_port = echo_srv.getsockname()[1]

        def run_echo() -> None:
            try:
                conn, _ = echo_srv.accept()
                with conn:
                    data = conn.recv(1024)
                    conn.sendall(b"ECHO:" + data)
            except OSError:
                pass

        # 2. Start local SOCKS5 (RFC 1928 + RFC 1929 auth) upstream mock
        socks_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        socks_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        socks_srv.bind(("127.0.0.1", 0))
        socks_srv.listen(4)
        socks_port = socks_srv.getsockname()[1]
        seen_auth: dict[str, str] = {}

        def run_socks5() -> None:
            try:
                conn, _ = socks_srv.accept()
                with conn:
                    ver, nmethods = _recv_exact(conn, 2)
                    methods = _recv_exact(conn, nmethods)
                    if ver != 5 or 2 not in methods:
                        return
                    conn.sendall(b"\x05\x02")  # require RFC 1929 user/pass
                    aver, ulen = _recv_exact(conn, 2)
                    uname = _recv_exact(conn, ulen).decode()
                    plen = _recv_exact(conn, 1)[0]
                    pw = _recv_exact(conn, plen).decode()
                    seen_auth["user"] = uname
                    seen_auth["pass"] = pw
                    if aver != 1 or uname != "prismuser" or pw != "prismpass":
                        conn.sendall(b"\x01\x01")
                        return
                    conn.sendall(b"\x01\x00")
                    cver, cmd, _rsv, atyp = _recv_exact(conn, 4)
                    if cver != 5 or cmd != 1 or atyp != 3:
                        return
                    dlen = _recv_exact(conn, 1)[0]
                    host = _recv_exact(conn, dlen).decode()
                    port = struct.unpack("!H", _recv_exact(conn, 2))[0]
                    target = socket.create_connection((host, port), timeout=3)
                    with target:
                        conn.sendall(b"\x05\x00\x00\x01\x7f\x00\x00\x01\x00\x00")
                        payload = conn.recv(1024)
                        target.sendall(payload)
                        reply = target.recv(1024)
                        conn.sendall(reply)
            except OSError:
                pass

        t_echo = threading.Thread(target=run_echo, daemon=True)
        t_socks = threading.Thread(target=run_socks5, daemon=True)
        t_echo.start()
        t_socks.start()

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                c.request(
                    "POST",
                    "/api/v1/proxies/start",
                    body=json.dumps({
                        "profile_id": "prof-socks-1",
                        "upstream_scheme": "socks5",
                        "upstream_host": "127.0.0.1",
                        "upstream_port": socks_port,
                        "username": "prismuser",
                        "password": "prismpass",
                    }),
                    headers={"Content-Type": "application/json"},
                )
                r = c.getresponse()
                info = json.loads(r.read().decode())
                self.assertEqual(r.status, 201)
                self.assertTrue(info["authenticated"])
                relay_port = int(info["local_port"])

                # Tunnel through prismd's native C++20 loopback HTTP CONNECT relay -> SOCKS5 -> echo
                with socket.create_connection(("127.0.0.1", relay_port), timeout=5) as s:
                    req = f"CONNECT 127.0.0.1:{echo_port} HTTP/1.1\r\nHost: 127.0.0.1:{echo_port}\r\n\r\n"
                    s.sendall(req.encode())
                    resp = s.recv(1024)
                    self.assertIn(b"200 Connection Established", resp)
                    s.sendall(b"PING-PRISM-SOCKS5")
                    echoed = s.recv(1024)
                    self.assertEqual(echoed, b"ECHO:PING-PRISM-SOCKS5")

                self.assertEqual(seen_auth, {"user": "prismuser", "pass": "prismpass"})

                c.request(
                    "POST",
                    "/api/v1/proxies/stop",
                    body=json.dumps({"profile_id": "prof-socks-1"}),
                    headers={"Content-Type": "application/json"},
                )
                rs = c.getresponse(); rs.read()
                self.assertEqual(rs.status, 200)
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)
                echo_srv.close()
                socks_srv.close()

    def test_05_real_device_capture_and_process_launcher_lifecycle(self) -> None:
        # Run real-device collector utility
        r_col = subprocess.run(
            [sys.executable, str(ROOT / "tools/capture/collect_device.py"), "--capture-id", "real-host-test-01"],
            capture_output=True, text=True, check=True,
        )
        cap_payload = json.loads(r_col.stdout)
        self.assertEqual(cap_payload["capture_id"], "real-host-test-01")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            # 1. Verify Zero-Stock-Chrome-Faking gate (409 when no verified engine and no test override)
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)

                # Import valid real-device capture -> 201
                c.request("POST", "/api/v1/captures/import", body=json.dumps(cap_payload), headers={"Content-Type": "application/json"})
                r_ok = c.getresponse()
                self.assertEqual(r_ok.status, 201, r_ok.read().decode())
                r_ok.read()

                # Reject contradictory Windows + Apple M4 capture -> 422
                bad_cap = {
                    "capture_id": "fake-win-apple",
                    "os_family": "windows",
                    "gpu_renderer": "ANGLE Metal Renderer: Apple M4",
                    "user_agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64)",
                }
                c.request("POST", "/api/v1/captures/import", body=json.dumps(bad_cap), headers={"Content-Type": "application/json"})
                r_bad = c.getresponse(); r_bad.read()
                self.assertEqual(r_bad.status, 422)

                # Create profile & verify unverified binary launch is refused with 409
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Launch-Test", "anchor_id": "linux-desktop", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                prof = json.loads(c.getresponse().read().decode())
                pid = prof["id"]

                c.request("POST", f"/api/v1/profiles/{pid}/launch", body=json.dumps({"binary_path": "/bin/sleep"}), headers={"Content-Type": "application/json"})
                r_ref = c.getresponse(); r_ref.read()
                self.assertEqual(r_ref.status, 409)
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

            # 2. Launch with PRISM_ALLOW_TEST_BINARY=1 using a clean test executable script
            test_bin = Path(td) / "mock_prism_engine.sh"
            test_bin.write_text("#!/bin/sh\nsleep 15\n", encoding="utf-8")
            os.chmod(test_bin, 0o755)

            port2 = _free_port()
            env = dict(os.environ)
            env["PRISM_ALLOW_TEST_BINARY"] = "1"
            proc2 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port2), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env,
            )
            try:
                _wait_ready(port2)
                c2 = http.client.HTTPConnection("127.0.0.1", port2, timeout=5)
                c2.request(
                    "POST",
                    f"/api/v1/profiles/{pid}/launch",
                    body=json.dumps({"binary_path": str(test_bin), "capture_id": "real-host-test-01"}),
                    headers={"Content-Type": "application/json"},
                )
                r_ln = c2.getresponse()
                ln = json.loads(r_ln.read().decode())
                self.assertEqual(r_ln.status, 200)
                self.assertTrue(ln["launched"])
                self.assertTrue(Path(ln["profile_config_path"]).is_file())
                self.assertTrue(Path(ln["user_data_dir"]).is_dir())

                # Verify running process is tracked
                c2.request("GET", "/api/v1/processes")
                pr = json.loads(c2.getresponse().read().decode())
                self.assertEqual(pr["count"], 1)
                self.assertEqual(pr["processes"][0]["profile_id"], pid)

                # Cleanly stop process
                c2.request("POST", f"/api/v1/profiles/{pid}/stop")
                r_st = c2.getresponse(); r_st.read()
                self.assertEqual(r_st.status, 200)

                c2.request("GET", "/api/v1/processes")
                pr2 = json.loads(c2.getresponse().read().decode())
                self.assertEqual(pr2["count"], 0)
                c2.close()
            finally:
                proc2.terminate()
                proc2.wait(timeout=5)



    def test_06_live_engine_registration_tamper_refusal_and_flutter_api_parity(self) -> None:
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            eng_bin = Path(td) / "prism-chromium-custom"
            eng_bin.write_text("#!/bin/sh\nsleep 15\n", encoding="utf-8")
            os.chmod(eng_bin, 0o755)

            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)

                # 1. Register custom engine via API -> 201
                c.request(
                    "POST",
                    "/api/v1/engines/register",
                    body=json.dumps({"engine": "chromium", "version": "M159-custom", "binary_path": str(eng_bin)}),
                    headers={"Content-Type": "application/json"},
                )
                r_reg = c.getresponse()
                reg = json.loads(r_reg.read().decode())
                self.assertEqual(r_reg.status, 201)
                self.assertTrue(reg["registered"])
                self.assertTrue(reg["integrity_valid"])

                # 2. Create profile & launch WITHOUT PRISM_ALLOW_TEST_BINARY -> 200 OK
                c.request(
                    "POST",
                    "/api/v1/profiles",
                    body=json.dumps({"name": "Verified-Launch", "anchor_id": "windows-11-rtx5090", "engine_flavor": "chromium"}),
                    headers={"Content-Type": "application/json"},
                )
                pid = json.loads(c.getresponse().read().decode())["id"]

                c.request("POST", f"/api/v1/profiles/{pid}/launch", body=json.dumps({}), headers={"Content-Type": "application/json"})
                r_ln = c.getresponse()
                self.assertEqual(r_ln.status, 200, r_ln.read().decode())
                r_ln.read()

                c.request("POST", f"/api/v1/profiles/{pid}/stop")
                r_st = c.getresponse(); r_st.read()
                self.assertEqual(r_st.status, 200)

                # 3. Tamper binary on disk -> integrity_valid=False and launch refused with 409
                with eng_bin.open("a", encoding="utf-8") as f:
                    f.write("# tampered\n")

                c.request("GET", "/api/v1/engines/status")
                st = json.loads(c.getresponse().read().decode())
                self.assertFalse(st["engines"][0]["integrity_valid"])

                c.request("POST", f"/api/v1/profiles/{pid}/launch", body=json.dumps({}), headers={"Content-Type": "application/json"})
                r_ref = c.getresponse(); r_ref.read()
                self.assertEqual(r_ref.status, 409)
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)

        # 4. Verify Flutter PrismApiClient route & payload parity with C++20 prismd
        dart = (ROOT / "app/lib/core/api/prism_api_client.dart").read_text(encoding="utf-8")
        for needle in (
            "/api/v1/engines/register",
            "/api/v1/proxies/start",
            "/api/v1/proxies/stop",
            "/api/v1/captures/import",
            "/api/v1/captures",
            "/api/v1/processes",
            "/api/v1/vault/encrypt",
            "/api/v1/vault/decrypt",
            "'engine_flavor'",
        ):
            self.assertIn(needle, dart, f"Missing {needle} in Flutter PrismApiClient")



    def test_07_live_encrypted_profile_export_import_and_corpus_validator(self) -> None:
        # 1. Run 5-platform Real-Device Capture Corpus Validator against native libprism_engine.so
        r_corp = subprocess.run(
            [sys.executable, str(ROOT / "tools/capture/validate_capture_corpus.py")],
            capture_output=True, text=True, check=True,
        )
        self.assertIn("Result: 410/410 PASS", r_corp.stdout)

        # 2. Export encrypted profile bundle from prismd #1 -> restore into clean prismd #2
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td1, tempfile.TemporaryDirectory(dir=str(ROOT)) as td2:
            p1 = _free_port()
            proc1 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(p1), "--data-dir", td1],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(p1)
                c1 = http.client.HTTPConnection("127.0.0.1", p1, timeout=5)
                for nm, anc, flv in (
                    ("Win11-Sync-A", "windows-11-rtx4070", "chromium"),
                    ("MacM3-Sync-B", "macos-15-m3pro", "gecko"),
                ):
                    c1.request(
                        "POST",
                        "/api/v1/profiles",
                        body=json.dumps({"name": nm, "anchor_id": anc, "engine_flavor": flv}),
                        headers={"Content-Type": "application/json"},
                    )
                    self.assertEqual(c1.getresponse().status, 201)

                c1.request(
                    "POST",
                    "/api/v1/profiles/export-encrypted",
                    body=json.dumps({"passphrase": "sync-bundle-secret-99"}),
                    headers={"Content-Type": "application/json"},
                )
                r_exp = c1.getresponse()
                bundle = json.loads(r_exp.read().decode())
                self.assertEqual(r_exp.status, 200)
                self.assertEqual(bundle["alg"], "AES-256-GCM")
                self.assertEqual(bundle["profile_count"], 2)
                c1.close()
            finally:
                proc1.terminate()
                proc1.wait(timeout=5)

            p2 = _free_port()
            proc2 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(p2), "--data-dir", td2],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(p2)
                c2 = http.client.HTTPConnection("127.0.0.1", p2, timeout=5)

                # Wrong passphrase -> 401
                bad = dict(bundle); bad["passphrase"] = "wrong-passphrase"
                c2.request("POST", "/api/v1/profiles/import-encrypted", body=json.dumps(bad), headers={"Content-Type": "application/json"})
                r_401 = c2.getresponse(); r_401.read()
                self.assertEqual(r_401.status, 401)

                # Correct passphrase -> 200 and 2 profiles restored
                good = dict(bundle); good["passphrase"] = "sync-bundle-secret-99"
                c2.request("POST", "/api/v1/profiles/import-encrypted", body=json.dumps(good), headers={"Content-Type": "application/json"})
                r_imp = c2.getresponse()
                imp = json.loads(r_imp.read().decode())
                self.assertEqual(r_imp.status, 200)
                self.assertEqual(imp["imported_count"], 2)

                c2.request("GET", "/api/v1/profiles")
                ls = json.loads(c2.getresponse().read().decode())
                names = sorted(p["name"] for p in ls["profiles"])
                self.assertEqual(names, ["MacM3-Sync-B", "Win11-Sync-A"])
                c2.close()
            finally:
                proc2.terminate()
                proc2.wait(timeout=5)



    def test_08_audit_ledger_hash_chain_tamper_and_qa_auditor(self) -> None:
        r_qa = subprocess.run([sys.executable, str(ROOT / "tools/audit_repo_qa.py")], capture_output=True, text=True, check=True)
        qa = json.loads(r_qa.stdout)
        self.assertEqual(qa["status"], "PASS")
        self.assertEqual(qa["summary"]["failed_checks"], 0)

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            p1 = _free_port()
            proc1 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(p1), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(p1)
                c1 = http.client.HTTPConnection("127.0.0.1", p1, timeout=5)
                c1.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Audit-P1", "anchor_id": "windows-11-rtx4070", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                self.assertEqual(c1.getresponse().status, 201)

                c1.request("GET", "/api/v1/audit-logs")
                al = json.loads(c1.getresponse().read().decode())
                self.assertGreaterEqual(al["count"], 1)
                self.assertTrue(al["chain_valid"])

                c1.request("GET", "/api/v1/audit-logs/verify")
                rv = c1.getresponse()
                self.assertEqual(rv.status, 200)
                self.assertTrue(json.loads(rv.read().decode())["chain_valid"])
                c1.close()
            finally:
                proc1.terminate()
                proc1.wait(timeout=5)

            log_path = Path(td) / "audit_ledger.log"
            self.assertTrue(log_path.is_file())
            log_path.write_text(log_path.read_text(encoding="utf-8").replace("Audit-P1", "Tampered"), encoding="utf-8")

            p2 = _free_port()
            proc2 = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(p2), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(p2)
                c2 = http.client.HTTPConnection("127.0.0.1", p2, timeout=5)
                c2.request("GET", "/api/v1/audit-logs/verify")
                rv2 = c2.getresponse()
                self.assertEqual(rv2.status, 409)
                self.assertFalse(json.loads(rv2.read().decode())["chain_valid"])
                c2.close()
            finally:
                proc2.terminate()
                proc2.wait(timeout=5)



    def test_09_profile_snapshots_and_sbom_generator(self) -> None:
        r_sbom = subprocess.run([sys.executable, str(ROOT / "tools/generate_sbom.py")], capture_output=True, text=True, check=True)
        sbom = json.loads(r_sbom.stdout)
        self.assertEqual(sbom.get("bomFormat"), "CycloneDX")

        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Snap-P1", "anchor_id": "windows-11-rtx4090", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                pid = json.loads(c.getresponse().read().decode())["id"]

                c.request("POST", f"/api/v1/profiles/{pid}/snapshots", body=json.dumps({"label": "pre-login-state"}), headers={"Content-Type": "application/json"})
                rs = c.getresponse()
                snap = json.loads(rs.read().decode())
                self.assertEqual(rs.status, 201)
                self.assertTrue(snap["verified"])

                c.request("GET", f"/api/v1/profiles/{pid}/snapshots")
                ls = json.loads(c.getresponse().read().decode())
                self.assertEqual(ls["count"], 1)
                self.assertTrue(ls["snapshots"][0]["verified"])
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)



    def test_10_policy_check_and_collision_audit(self) -> None:
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "DupName", "anchor_id": "win11-rtx4090", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                pid1 = json.loads(c.getresponse().read().decode())["id"]
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "DupName", "anchor_id": "win11-rtx4090", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                self.assertEqual(c.getresponse().status, 201)

                # Launch policy should block when no verified engine is installed
                c.request("POST", f"/api/v1/profiles/{pid1}/policy-check", body="{}", headers={"Content-Type": "application/json"})
                pol = json.loads(c.getresponse().read().decode())
                self.assertFalse(pol["launch_allowed"])
                self.assertGreaterEqual(len(pol["blockers"]), 1)

                # Collision audit should detect duplicate name & anchor
                c.request("GET", "/api/v1/profiles/collision-audit")
                col = json.loads(c.getresponse().read().decode())
                self.assertEqual(col["total_profiles"], 2)
                self.assertEqual(col["duplicate_names"], 1)
                self.assertEqual(col["duplicate_anchors"], 1)
                self.assertLess(col["uniqueness_score"], 100)
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)



    def test_11_totp_rfc6238_and_profile_clone(self) -> None:
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)

                # RFC 6238 TOTP valid base32 secret -> 6-digit code
                c.request("POST", "/api/v1/vault/totp", body=json.dumps({"secret": "JBSWY3DPEHPK3PXP"}), headers={"Content-Type": "application/json"})
                rt = c.getresponse()
                totp = json.loads(rt.read().decode())
                self.assertEqual(rt.status, 200)
                self.assertEqual(len(totp["code"]), 6)
                self.assertTrue(totp["code"].isdigit())
                self.assertGreaterEqual(totp["remaining_seconds"], 1)

                # Invalid base32 secret -> 400
                c.request("POST", "/api/v1/vault/totp", body=json.dumps({"secret": "!!!invalid!!!"}), headers={"Content-Type": "application/json"})
                rb = c.getresponse(); rb.read()
                self.assertEqual(rb.status, 400)

                # Create profile & clone it
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Origin-P1", "anchor_id": "macos15-m3-imac", "engine_flavor": "gecko"}), headers={"Content-Type": "application/json"})
                src = json.loads(c.getresponse().read().decode())

                c.request("POST", f"/api/v1/profiles/{src['id']}/clone", body=json.dumps({"name": "Clone-P1"}), headers={"Content-Type": "application/json"})
                rc = c.getresponse()
                cl = json.loads(rc.read().decode())
                self.assertEqual(rc.status, 201)
                self.assertNotEqual(cl["id"], src["id"])
                self.assertEqual(cl["name"], "Clone-P1")
                self.assertEqual(cl["anchor_id"], "macos15-m3-imac")
                self.assertEqual(cl["engine_flavor"], "gecko")
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)



    def test_12_netscape_cookie_parser_and_daemon_stats(self) -> None:
        with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
            port = _free_port()
            proc = subprocess.Popen(
                [str(PRISMD), "--host", "127.0.0.1", "--port", str(port), "--data-dir", td],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            )
            try:
                _wait_ready(port)
                c = http.client.HTTPConnection("127.0.0.1", port, timeout=5)

                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Stat-Chr", "anchor_id": "w11", "engine_flavor": "chromium"}), headers={"Content-Type": "application/json"})
                self.assertEqual(c.getresponse().status, 201)
                c.request("POST", "/api/v1/profiles", body=json.dumps({"name": "Stat-Gck", "anchor_id": "mac14", "engine_flavor": "gecko"}), headers={"Content-Type": "application/json"})
                self.assertEqual(c.getresponse().status, 201)

                c.request("GET", "/api/v1/stats")
                st = json.loads(c.getresponse().read().decode())
                self.assertEqual(st["profiles_total"], 2)
                self.assertEqual(st["chromium_profiles"], 1)
                self.assertEqual(st["gecko_profiles"], 1)
                self.assertTrue(st["audit_chain_valid"])

                sample = "# Netscape HTTP Cookie File\n#HttpOnly_.example.com\tTRUE\t/\tTRUE\t1893456000\tsid\tabc123\nmalformed_line\n"
                c.request("POST", "/api/v1/vault/parse-cookies", body=json.dumps({"netscape_text": sample}), headers={"Content-Type": "application/json"})
                rc = c.getresponse()
                ck = json.loads(rc.read().decode())
                self.assertEqual(rc.status, 200)
                self.assertEqual(ck["count"], 1)
                self.assertEqual(ck["skipped_lines"], 1)
                self.assertEqual(ck["cookies"][0]["name"], "sid")
                c.close()
            finally:
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
