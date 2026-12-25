#!/usr/bin/env python3
"""Tiny persistent serial console daemon/client for the Gecko9 9front VM."""
import json, os, select, socket, sys, time

VM = "/tmp/opencode/gecko9-vm"
SER = VM + "/serial.sock"
CTL = VM + "/ctl.sock"
LOG = VM + "/serial.log"

def run_daemon():
    try:
        os.unlink(CTL)
    except FileNotFoundError:
        pass
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(CTL)
    srv.listen(8)
    ser = None
    while ser is None:
        try:
            ser = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            ser.connect(SER)
        except OSError:
            ser.close()
            ser = None
            time.sleep(0.1)
    ser.setblocking(False)
    srv.setblocking(False)
    log = open(LOG, "ab", buffering=0)
    pending = bytearray()

    def pump(timeout, stop=None):
        nonlocal pending
        end = time.monotonic() + timeout
        while True:
            left = end - time.monotonic()
            if left <= 0:
                return False
            if stop is not None and stop(pending):
                return True
            r, _, _ = select.select([ser], [], [], min(left, 0.1))
            if r:
                try:
                    d = ser.recv(65536)
                except OSError:
                    d = b""
                if not d:
                    time.sleep(0.05)
                    continue
                pending.extend(d)
                log.write(d)
        return False

    def handle(req):
        nonlocal pending
        op = req.get("op", "cmd")
        timeout = float(req.get("timeout", 5.0))
        pat = req.get("expect")
        patb = pat.encode() if isinstance(pat, str) else None
        start = len(pending)
        if op in ("cmd", "raw", "line"):
            if op == "cmd":
                data = (req["cmd"] + "\n").encode("utf-8", "surrogateescape")
            elif op == "line":
                data = (req["cmd"] + "\n").encode("utf-8", "surrogateescape")
            else:
                data = bytes.fromhex(req["hex"])
            ser.sendall(data)
            if patb is not None:
                pump(timeout, lambda b: patb in b[start:])
            elif req.get("idle", True):
                # wait until no output for idle_time (default 0.4s)
                idle = float(req.get("idle_time", 0.4))
                end = time.monotonic() + timeout
                last = time.monotonic()
                seen = len(pending)
                while time.monotonic() < end:
                    pump(0.1)
                    if len(pending) != seen:
                        seen = len(pending)
                        last = time.monotonic()
                    if time.monotonic() - last >= idle:
                        break
            else:
                pump(timeout)
        elif op == "wait":
            if patb is not None:
                pump(timeout, lambda b: patb in b[start:])
            else:
                pump(timeout)
        elif op == "snapshot":
            pass
        elif op == "clear":
            pending.clear()
            return {"ok": True, "out": ""}
        else:
            return {"ok": False, "err": "bad op"}
        out = bytes(pending[start:])
        # keep recent tail for future pattern searches; drop returned prefix
        del pending[:start]
        return {"ok": True, "out": out.decode("utf-8", "replace"),
                "menu": json.dumps(req)}

    while True:
        r, _, _ = select.select([srv, ser], [], [], 0.1)
        if ser in r:
            try:
                d = ser.recv(65536)
            except OSError:
                d = b""
            if d:
                pending.extend(d)
                log.write(d)
        if srv in r:
            c, _ = srv.accept()
            f = c.makefile("rwb")
            try:
                line = f.readline()
                if line:
                    req = json.loads(line)
                    resp = handle(req)
                    f.write((json.dumps(resp) + "\n").encode("utf-8", "replace"))
                    f.flush()
            except Exception as e:
                try:
                    f.write((json.dumps({"ok": False, "err": repr(e)}) + "\n").encode())
                    f.flush()
                except OSError:
                    pass
            finally:
                f.close()
                c.close()

def client(req):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.connect(CTL)
    s.sendall((json.dumps(req) + "\n").encode())
    data = b""
    while not data.endswith(b"\n"):
        d = s.recv(65536)
        if not d:
            break
        data += d
    s.close()
    return json.loads(data.decode("utf-8", "replace"))

def main():
    if len(sys.argv) < 2:
        run_daemon()
        return
    cmd = sys.argv[1]
    if cmd == "daemon":
        run_daemon()
    elif cmd == "cmd":
        text = sys.argv[2]
        timeout = float(sys.argv[3]) if len(sys.argv) > 3 else 5.0
        pat = sys.argv[4] if len(sys.argv) > 4 else None
        r = client({"op": "cmd", "cmd": text, "timeout": timeout, "expect": pat})
        sys.stdout.write(r.get("out", ""))
        if not r.get("ok"):
            sys.stderr.write(r.get("err", "") + "\n")
            sys.exit(1)
    elif cmd == "wait":
        timeout = float(sys.argv[2]) if len(sys.argv) > 2 else 10.0
        pat = sys.argv[3] if len(sys.argv) > 3 else None
        r = client({"op": "wait", "timeout": timeout, "expect": pat})
        sys.stdout.write(r.get("out", ""))
    elif cmd == "snapshot":
        r = client({"op": "snapshot"})
        sys.stdout.write(r.get("out", ""))
    elif cmd == "raw":
        h = sys.argv[2]
        timeout = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0
        pat = sys.argv[4] if len(sys.argv) > 4 else None
        r = client({"op": "raw", "hex": h, "timeout": timeout, "expect": pat})
        sys.stdout.write(r.get("out", ""))
    else:
        sys.stderr.write("usage: p9.py daemon | cmd <text> [timeout] [expect] | wait ... | snapshot | raw <hex>\n")
        sys.exit(2)

if __name__ == "__main__":
    main()
