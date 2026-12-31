#!/usr/bin/env python3
"""Host-side JS shell shim that runs commands in the stock 9front test VM.

The SpiderMonkey Python harnesses invoke this file in place of the native shell
binary. Arguments are forwarded over TCP to plan9-agent in the guest; stdout,
stderr and the numeric exit status are returned unchanged. Paths under the
Firefox js/src tree are translated to the guest's /js/src extraction.
"""
import os
import socket
import struct
import sys

HOST = os.environ.get("JS_REMOTE_HOST", "127.0.0.1")
PORT = int(os.environ.get("JS_REMOTE_PORT", "20701"))
TIMEOUT = int(os.environ.get("JS_REMOTE_TIMEOUT", "120"))

HOST_BASE = os.environ.get(
    "JS_REMOTE_HOST_BASE", "/home/jxstkxrsty/firefox-878c1c96/js/src"
)
GUEST_BASE = os.environ.get("JS_REMOTE_GUEST_BASE", "/tmp/js-src")


def translate(s):
    return s.replace(HOST_BASE, GUEST_BASE)


def pack_str(s):
    b = os.fsencode(s)
    return struct.pack("<I", len(b)) + b


def recv_exact(sock, n):
    chunks = []
    left = n
    while left:
        b = sock.recv(left)
        if not b:
            raise EOFError("short response from guest agent")
        chunks.append(b)
        left -= len(b)
    return b"".join(chunks)


def write_all(fd, data):
    view = memoryview(data)
    while view:
        n = os.write(fd, view)
        view = view[n:]


def run_request(args, cwd, timeout=TIMEOUT):
    payload = struct.pack("<II", len(args), timeout)
    payload += pack_str(cwd)
    payload += pack_str(os.environ.get("TZ", ""))
    for a in args:
        payload += pack_str(a)

    with socket.create_connection((HOST, PORT), timeout=timeout + 15) as s:
        s.settimeout(timeout + 20)
        s.sendall(payload)
        code = struct.unpack("<I", recv_exact(s, 4))[0]
        outlen = struct.unpack("<I", recv_exact(s, 4))[0]
        out = recv_exact(s, outlen) if outlen else b""
        errlen = struct.unpack("<I", recv_exact(s, 4))[0]
        err = recv_exact(s, errlen) if errlen else b""
    return code, out, err


def main():
    args = [translate(a) for a in sys.argv[1:]]
    cwd = translate(os.getcwd())
    try:
        code, out, err = run_request(args, cwd)
    except Exception as e:
        sys.stderr.write(f"js-remote: {e}\n")
        return 125
    if out:
        write_all(1, out)
    if err:
        write_all(2, err)
    return code & 0xFF


if __name__ == "__main__":
    sys.exit(main())
