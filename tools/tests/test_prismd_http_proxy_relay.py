# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0

"""Live E2E tests for native C++20 `prismd` loopback HTTP CONNECT proxy relay."""

from __future__ import annotations

import base64
import http.client
import json
import select
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
PRISMD = ROOT / "daemon" / "prismd"

VALID_USER = "prismhttp"
VALID_PASS = "secret42"
WRONG_PASS = "wrongpw"
EXPECTED_AUTH_HEADER = (
    "Basic " + base64.b64encode(f"{VALID_USER}:{VALID_PASS}".encode("utf-8")).decode("ascii")
)
WRONG_AUTH_HEADER = (
    "Basic " + base64.b64encode(f"{VALID_USER}:{WRONG_PASS}".encode("utf-8")).decode("ascii")
)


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


def _recv_http_headers(sock: socket.socket, limit: int = 8192) -> bytes:
    buf = bytearray()
    while b"\r\n\r\n" not in buf and len(buf) < limit:
        chunk = sock.recv(1024)
        if not chunk:
            break
        buf.extend(chunk)
    return bytes(buf)


def _pump_bidirectional(a: socket.socket, b: socket.socket, timeout: float = 5.0) -> None:
    sockets = [a, b]
    while True:
        readable, _, errored = select.select(sockets, [], sockets, timeout)
        if errored or not readable:
            return
        for src in readable:
            dst = b if src is a else a
            data = src.recv(4096)
            if not data:
                return
            dst.sendall(data)


class _LocalTcpEchoServer:
    """Loopback TCP echo server replying with `ECHO:<payload>`."""

    def __init__(self) -> None:
        self._srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self._srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self._srv.bind(("127.0.0.1", 0))
        self._srv.listen(8)
        self._srv.settimeout(0.2)
        self.port: int = int(self._srv.getsockname()[1])
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._serve, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        self._srv.close()
        self._thread.join(timeout=2.0)

    def _serve(self) -> None:
        while not self._stop.is_set():
            try:
                conn, _ = self._srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._handle, args=(conn,), daemon=True).start()

    @staticmethod
    def _handle(conn: socket.socket) -> None:
        with conn:
            conn.settimeout(3.0)
            try:
                data = conn.recv(4096)
                if data:
                    conn.sendall(b"ECHO:" + data)
            except OSError:
                pass


class _UpstreamHttpConnectProxy:
    """Local upstream HTTP CONNECT proxy enforcing Proxy-Authorization Basic auth."""

    def __init__(self, required_auth_header: str) -> None:
        self._required_auth = required_auth_header
        self._srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self._srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self._srv.bind(("127.0.0.1", 0))
        self._srv.listen(8)
        self._srv.settimeout(0.2)
        self.port: int = int(self._srv.getsockname()[1])
        self._stop = threading.Event()
        self._lock = threading.Lock()
        self.seen_auth_headers: list[str] = []
        self._thread = threading.Thread(target=self._serve, daemon=True)

    def start(self) -> None:
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        self._srv.close()
        self._thread.join(timeout=2.0)

    def _serve(self) -> None:
        while not self._stop.is_set():
            try:
                conn, _ = self._srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._handle_client, args=(conn,), daemon=True).start()

    def _handle_client(self, conn: socket.socket) -> None:
        with conn:
            conn.settimeout(5.0)
            try:
                raw = _recv_http_headers(conn)
                if not raw:
                    return
                header_block = raw.split(b"\r\n\r\n", 1)[0].decode("iso-8859-1")
                lines = header_block.split("\r\n")
                if not lines:
                    return
                parts = lines[0].split()
                if len(parts) < 2 or parts[0].upper() != "CONNECT":
                    conn.sendall(
                        b"HTTP/1.1 405 Method Not Allowed\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
                    )
                    return

                headers: dict[str, str] = {}
                for line in lines[1:]:
                    if ":" in line:
                        k, v = line.split(":", 1)
                        headers[k.strip().lower()] = v.strip()

                auth_val = headers.get("proxy-authorization", "")
                with self._lock:
                    self.seen_auth_headers.append(auth_val)

                if auth_val != self._required_auth:
                    conn.sendall(
                        b"HTTP/1.1 407 Proxy Authentication Required\r\n"
                        b'Proxy-Authenticate: Basic realm="prism-upstream"\r\n'
                        b"Content-Length: 0\r\n"
                        b"Connection: close\r\n\r\n"
                    )
                    return

                target_host, target_port_s = parts[1].rsplit(":", 1)
                target_port = int(target_port_s)
                with socket.create_connection((target_host, target_port), timeout=3.0) as target:
                    conn.sendall(b"HTTP/1.1 200 Connection Established\r\n\r\n")
                    _pump_bidirectional(conn, target)
            except OSError:
                pass


class TestPrismdHttpProxyRelay(unittest.TestCase):
    def test_http_connect_relay_basic_auth_success_and_wrong_password_502(self) -> None:
        self.assertTrue(PRISMD.is_file(), "daemon/prismd binary missing")

        echo_srv = _LocalTcpEchoServer()
        upstream_proxy = _UpstreamHttpConnectProxy(required_auth_header=EXPECTED_AUTH_HEADER)
        echo_srv.start()
        upstream_proxy.start()

        try:
            with tempfile.TemporaryDirectory(dir=str(ROOT)) as td:
                daemon_port = _free_port()
                with subprocess.Popen(
                    [str(PRISMD), "--host", "127.0.0.1", "--port", str(daemon_port), "--data-dir", td],
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    text=True,
                ) as proc:
                    try:
                        _wait_ready(daemon_port)
                        client = http.client.HTTPConnection("127.0.0.1", daemon_port, timeout=5)
                        try:
                            # 1. Start relay with valid HTTP Basic credentials
                            client.request(
                                "POST",
                                "/api/v1/proxies/start",
                                body=json.dumps(
                                    {
                                        "profile_id": "prof-http-valid",
                                        "upstream_scheme": "http",
                                        "upstream_host": "127.0.0.1",
                                        "upstream_port": upstream_proxy.port,
                                        "username": VALID_USER,
                                        "password": VALID_PASS,
                                    }
                                ),
                                headers={"Content-Type": "application/json"},
                            )
                            r_start = client.getresponse()
                            info = json.loads(r_start.read().decode("utf-8"))
                            self.assertEqual(r_start.status, 201)
                            self.assertTrue(info["authenticated"])
                            relay_port = int(info["local_port"])

                            # 2. Tunnel through prismd loopback relay -> upstream HTTP proxy -> echo
                            with socket.create_connection(("127.0.0.1", relay_port), timeout=5.0) as s:
                                connect_req = (
                                    f"CONNECT 127.0.0.1:{echo_srv.port} HTTP/1.1\r\n"
                                    f"Host: 127.0.0.1:{echo_srv.port}\r\n\r\n"
                                )
                                s.sendall(connect_req.encode("ascii"))
                                resp = _recv_http_headers(s)
                                self.assertIn(b"200 Connection Established", resp)

                                s.sendall(b"HELLO-HTTP-RELAY")
                                echoed = s.recv(1024)
                                self.assertEqual(echoed, b"ECHO:HELLO-HTTP-RELAY")

                            self.assertIn(EXPECTED_AUTH_HEADER, upstream_proxy.seen_auth_headers)

                            # 3. Start a second relay with wrong password and expect 502 Bad Gateway
                            client.request(
                                "POST",
                                "/api/v1/proxies/start",
                                body=json.dumps(
                                    {
                                        "profile_id": "prof-http-badpw",
                                        "upstream_scheme": "http",
                                        "upstream_host": "127.0.0.1",
                                        "upstream_port": upstream_proxy.port,
                                        "username": VALID_USER,
                                        "password": WRONG_PASS,
                                    }
                                ),
                                headers={"Content-Type": "application/json"},
                            )
                            r_bad_start = client.getresponse()
                            bad_info = json.loads(r_bad_start.read().decode("utf-8"))
                            self.assertEqual(r_bad_start.status, 201)
                            bad_relay_port = int(bad_info["local_port"])

                            with socket.create_connection(("127.0.0.1", bad_relay_port), timeout=5.0) as s:
                                connect_req = (
                                    f"CONNECT 127.0.0.1:{echo_srv.port} HTTP/1.1\r\n"
                                    f"Host: 127.0.0.1:{echo_srv.port}\r\n\r\n"
                                )
                                s.sendall(connect_req.encode("ascii"))
                                resp = _recv_http_headers(s)
                                self.assertIn(b"502 Bad Gateway", resp)

                            self.assertIn(WRONG_AUTH_HEADER, upstream_proxy.seen_auth_headers)

                            # 4. Stop both relays cleanly
                            for pid in ("prof-http-valid", "prof-http-badpw"):
                                client.request(
                                    "POST",
                                    "/api/v1/proxies/stop",
                                    body=json.dumps({"profile_id": pid}),
                                    headers={"Content-Type": "application/json"},
                                )
                                r_stop = client.getresponse()
                                r_stop.read()
                                self.assertEqual(r_stop.status, 200)
                        finally:
                            client.close()
                    finally:
                        proc.terminate()
                        proc.wait(timeout=5)
        finally:
            echo_srv.stop()
            upstream_proxy.stop()


if __name__ == "__main__":
    unittest.main(verbosity=2)
