#!/usr/bin/env python3
"""Run the Gecko9 constrained-memory JS tests natively on stock 9front.

Each test runs in a fresh JS shell process after setting /env/GECKO9_MAX_MEM
from the guest serial console. The shell artifact and tracked test scripts are
served to the guest over QEMU user networking and executed there.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from p9guest import HttpFiles, guest_fetch, open_guest  # noqa: E402

TEST_DIR = Path(__file__).resolve().parent


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument(
        "--socket",
        default=os.environ.get("GECKO9_VM_SOCKET"),
        help="QEMU serial Unix socket (default: $GECKO9_VM_SOCKET or tests path)",
    )
    ap.add_argument(
        "--fresh-vm",
        action="store_true",
        help="launch a fresh VM using RUST9_VM_DIR/vm.py instead of an existing socket",
    )
    ap.add_argument(
        "--shell",
        default=os.environ.get(
            "GECKO9_JS_SHELL", str(ROOT / "js/obj-plan9/dist/bin/js")
        ),
        help="host SpiderMonkey JS shell binary to upload",
    )
    args = ap.parse_args()

    shell = Path(args.shell)
    if not shell.is_file():
        raise SystemExit(
            f"missing JS shell artifact: {shell} (build the shell first or pass --shell)"
        )
    tests = {
        "oom_gc_recovery.js": TEST_DIR / "oom_gc_recovery.js",
        "rope_substring_fallback.js": TEST_DIR / "rope_substring_fallback.js",
    }

    print("# Gecko9 native constrained-memory JS tests", flush=True)
    print(f"# Generated: {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}")
    print(f"# JS shell: {shell} bytes={shell.stat().st_size} sha256={sha256(shell)}")
    for name, path in tests.items():
        print(f"# Test {name}: bytes={path.stat().st_size} sha256={sha256(path)}")
    if args.fresh_vm:
        print("# Target: fresh QEMU stock 9front VM via RUST9_VM_DIR/vm.py")
    else:
        print(
            "# Target: running QEMU stock 9front VM serial socket "
            f"{args.socket or 'default'}"
        )
    print(flush=True)

    mapping = {"/js": shell}
    guest_paths = {}
    for name, path in tests.items():
        url = f"/tests/{name}"
        mapping[url] = path
        guest_paths[name] = f"/tmp/gecko9_{name}"

    guest = open_guest(args.socket, fresh_vm=args.fresh_vm)
    http = HttpFiles(mapping)
    passed = 0
    failed = 0
    try:
        guest.cmd("ip/ipconfig", timeout=60)
        guest_fetch(guest, http, "/js", "/tmp/gecko9_js", True, timeout=300)
        for name, guest_path in guest_paths.items():
            guest_fetch(
                guest, http, f"/tests/{name}", guest_path, False, timeout=120
            )

        cases = [
            (
                "oom_gc_recovery",
                "64M",
                "/tmp/gecko9_js /tmp/gecko9_oom_gc_recovery.js",
                "OOM_GC_RECOVERY_PASS",
            ),
            (
                "rope_substring_fallback",
                "32M",
                "/tmp/gecko9_js /tmp/gecko9_rope_substring_fallback.js",
                "ROPE_SUBSTRING_FALLBACK_PASS",
            ),
        ]

        for name, mem, command, expected in cases:
            guest.cmd(f"echo {mem} > /env/GECKO9_MAX_MEM", timeout=30)
            start = time.monotonic()
            out = guest.cmd(
                f"if ({command}) echo GECKO9_CASE_RC0", timeout=180
            )
            elapsed = time.monotonic() - start
            print(f"=== CASE {name} GECKO9_MAX_MEM={mem} elapsed={elapsed:.2f}s")
            print(out, end="" if out.endswith("\n") else "\n")
            ok = (
                expected in out
                and "GECKO9_CASE_RC0" in out
                and "uncaught exception" not in out
            )
            if ok:
                passed += 1
                print(f"=== CASE_PASS {name}\n", flush=True)
            else:
                failed += 1
                print(f"=== CASE_FAIL {name}\n", flush=True)

        print(
            f"NATIVE_JS_TEST_SUMMARY cases={len(cases)} passed={passed} "
            f"failed={failed}"
        )
        if failed == 0:
            print("NATIVE_JS_TEST_PASS")
        else:
            print("NATIVE_JS_TEST_FAIL")
        return 0 if failed == 0 else 1
    finally:
        try:
            guest.cmd("rm -f /env/GECKO9_MAX_MEM", timeout=30)
        except Exception:
            pass
        http.close()
        guest.close()


if __name__ == "__main__":
    sys.exit(main())
