#!/usr/bin/env python3
"""Host-side serial console and one-shot HTTP file transfer for 9front tests.

The native Gecko9 tests run inside a stock 9front QEMU guest.  This helper is
deliberately small: it connects to an already-running QEMU serial socket (or
launches the external rust9-eval VM harness), sends rc commands, and serves
selected host files to the guest over QEMU user networking via 10.0.2.2.
"""
from __future__ import annotations

import http.server
import os
import select
import socket
import sys
import threading
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SOCKET = os.environ.get(
    "GECKO9_VM_SOCKET", "/tmp/opencode/rust9-vm/serial.sock"
)


class SerialGuest:
    """Line-oriented client for the 9front serial console."""

    def __init__(self, socket_path: str | None = None, timeout: float = 30.0):
        path = socket_path or DEFAULT_SOCKET
        deadline = time.monotonic() + timeout
        last_error: OSError | None = None
        while True:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                s.connect(path)
                self.sock = s
                break
            except OSError as exc:
                last_error = exc
                s.close()
                if time.monotonic() >= deadline:
                    raise TimeoutError(
                        f"cannot connect to guest serial socket {path}: {last_error}"
                    )
                time.sleep(0.1)
        self.buf = bytearray()

    def pump(self, timeout: float = 0.2) -> None:
        end = time.monotonic() + timeout
        while True:
            left = end - time.monotonic()
            if left <= 0:
                return
            r, _, _ = select.select([self.sock], [], [], min(left, 0.2))
            if not r:
                return
            try:
                data = self.sock.recv(65536)
            except BlockingIOError:
                continue
            if not data:
                return
            self.buf.extend(data)

    def wait_for(self, pattern: bytes, timeout: float = 180.0) -> bytes:
        if isinstance(pattern, str):
            pattern = pattern.encode()
        end = time.monotonic() + timeout
        while pattern not in self.buf:
            if time.monotonic() >= end:
                tail = bytes(self.buf[-4000:]).decode("utf-8", "replace")
                raise TimeoutError(
                    f"timed out waiting for {pattern!r}; tail:\n{tail}"
                )
            self.pump(0.2)
        return bytes(self.buf)

    def send(self, data: str) -> None:
        self.sock.sendall(data.encode())

    def cmd(self, line: str, timeout: float = 180.0) -> str:
        self.buf.clear()
        self.send(line + "\n")
        out = self.wait_for(b"term% ", timeout)
        return out.decode("utf-8", "replace").replace("\r", "")

    def close(self) -> None:
        self.sock.close()


class FreshVMGuest(SerialGuest):
    """Serial guest backed by the external rust9-eval vm.py harness."""

    def __init__(self, mem: int = 1000, smp: int = 2):
        vm_dir = Path(
            os.environ.get("RUST9_VM_DIR", str(Path.home() / "rust9-eval"))
        )
        sys.path.insert(0, str(vm_dir))
        import vm  # type: ignore

        self.vm = vm.VM(mem=mem, smp=smp)
        try:
            self.vm.wait_for(b"bootargs is", 180)
            self.vm.send("\n")
            self.vm.buf.clear()
            self.vm.wait_for(b"term% ", 180)
        except Exception:
            self.vm.close()
            raise
        self.buf = bytearray()

    def cmd(self, line: str, timeout: float = 180.0) -> str:
        return self.vm.cmd(line, timeout=timeout).replace("\r", "")

    def close(self) -> None:
        self.vm.close()


def open_guest(socket_path: str | None = None, fresh_vm: bool = False):
    if fresh_vm:
        return FreshVMGuest()
    return SerialGuest(socket_path)


class _HttpHandler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):  # noqa: N802
        path = self.path.split("?", 1)[0]
        local = self.server.file_map.get(path)
        if not local:
            self.send_error(404)
            return
        p = Path(local)
        if not p.is_file():
            self.send_error(404)
            return
        size = p.stat().st_size
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Length", str(size))
        self.end_headers()
        with p.open("rb") as f:
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                self.wfile.write(chunk)

    def log_message(self, format, *args):  # noqa: A003
        pass


class HttpFiles:
    """Temporary HTTP server exposing exact URL paths to the guest."""

    def __init__(self, mapping: dict[str, str | Path]):
        self.mapping = {k: str(Path(v).resolve()) for k, v in mapping.items()}
        httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), _HttpHandler)
        httpd.file_map = self.mapping
        self.httpd = httpd
        self.port = httpd.server_address[1]
        self.thread = threading.Thread(target=httpd.serve_forever, daemon=True)
        self.thread.start()

    @property
    def guest_base(self) -> str:
        return f"http://10.0.2.2:{self.port}"

    def close(self) -> None:
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join(timeout=5)


def guest_fetch(
    guest,
    http: HttpFiles,
    url_path: str,
    guest_path: str,
    executable: bool = False,
    timeout: float = 300.0,
) -> str:
    """Download one host file into the guest and verify its size."""
    local = Path(http.mapping[url_path])
    expected_size = local.stat().st_size
    guest.cmd(f"rm -f {guest_path}", timeout=30)
    fetch_out = guest.cmd(
        f"hget {http.guest_base}{url_path} > {guest_path}", timeout=timeout
    )
    ls_out = guest.cmd(f"ls -l {guest_path}", timeout=30)
    if str(expected_size) not in ls_out:
        raise RuntimeError(
            f"guest fetch size mismatch for {url_path}: expected {expected_size}\n"
            f"{fetch_out}{ls_out}"
        )
    if executable:
        guest.cmd(f"chmod +x {guest_path}", timeout=30)
    return ls_out
