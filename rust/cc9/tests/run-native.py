#!/usr/bin/env python3
"""Build and run the native cc9 allocator/ceiling tests on stock 9front.

By default this connects to a running QEMU guest's serial socket. Pass
--fresh-vm to launch the external rust9-eval vm.py VM instead. The test
binaries are compiled on the Linux host with js/cc9-clang, served to the guest
over QEMU user networking, and executed there as native 9front a.out programs.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from p9guest import HttpFiles, guest_fetch, open_guest  # noqa: E402

TEST_DIR = Path(__file__).resolve().parent
DEFAULT_OUT = ROOT / "rust/cc9/build/tests"
CFLAGS = [
    "-O2",
    "-fno-builtin",
    "-Wall",
    "-Wextra",
    "-Wno-non-power-of-two-alignment",
    "-Wno-alloc-size",
]


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def build(cc9_clang: Path, out_dir: Path) -> dict[str, Path]:
    out_dir.mkdir(parents=True, exist_ok=True)
    binaries = {}
    for name in ("test_allocator", "test_mem_limit"):
        src = TEST_DIR / f"{name}.c"
        out = out_dir / name
        cmd = [
            str(cc9_clang),
            *CFLAGS,
            str(src),
            "-o",
            str(out),
        ]
        print("BUILD", " ".join(cmd), flush=True)
        subprocess.run(cmd, cwd=ROOT, check=True)
        binaries[name] = out
    return binaries


def check_output(name: str, expected: str, text: str) -> bool:
    if expected not in text:
        print(f"CASE_FAIL {name}: missing {expected!r}", flush=True)
        return False
    if "FAIL" in text.replace("failures=0", ""):
        if "MEM_LIMIT_TEST_FAIL" in text or "ALLOCATOR_TEST_FAIL" in text:
            print(f"CASE_FAIL {name}: failure marker present", flush=True)
            return False
        for line in text.splitlines():
            if line.startswith("FAIL ") or "uncaught exception" in line:
                print(f"CASE_FAIL {name}: {line}", flush=True)
                return False
    return True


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
        "--cc9-clang",
        default=os.environ.get("CC9_CLANG", str(ROOT / "js/cc9-clang")),
        help="host cc9 C compiler wrapper",
    )
    ap.add_argument(
        "--out-dir",
        default=os.environ.get("GECKO9_TEST_BUILD", str(DEFAULT_OUT)),
        help="directory for built native test binaries",
    )
    ap.add_argument(
        "--no-build", action="store_true", help="reuse existing binaries"
    )
    args = ap.parse_args()

    cc9_clang = Path(args.cc9_clang)
    out_dir = Path(args.out_dir)
    print("# Gecko9 native cc9 allocator tests", flush=True)
    print(f"# Generated: {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}")
    print(f"# Host compiler: {cc9_clang}")
    print(f"# CFLAGS: {' '.join(CFLAGS)}")
    if args.fresh_vm:
        print("# Target: fresh QEMU stock 9front VM via RUST9_VM_DIR/vm.py")
    else:
        print(
            "# Target: running QEMU stock 9front VM serial socket "
            f"{args.socket or 'default'}"
        )

    if args.no_build:
        binaries = {
            name: out_dir / name for name in ("test_allocator", "test_mem_limit")
        }
        for path in binaries.values():
            if not path.is_file():
                raise SystemExit(f"missing binary: {path}")
    else:
        binaries = build(cc9_clang, out_dir)
    for name, path in binaries.items():
        print(f"# Binary {name}: {path} bytes={path.stat().st_size} sha256={sha256(path)}")
    for archive in (
        ROOT / "rust/cc9/build/cc9/lib/libcc9cxx.a",
        ROOT / "rust/cc9/build/cc9/lib/libcc9m.a",
    ):
        if archive.is_file():
            print(f"# Runtime {archive.name} sha256={sha256(archive)}")
    print(flush=True)

    guest = open_guest(args.socket, fresh_vm=args.fresh_vm)
    http = HttpFiles(
        {
            "/test_allocator": binaries["test_allocator"],
            "/test_mem_limit": binaries["test_mem_limit"],
        }
    )
    passed = 0
    failed = 0
    try:
        guest.cmd("ip/ipconfig", timeout=60)
        guest_fetch(guest, http, "/test_allocator", "/tmp/gecko9_test_allocator", True)
        guest_fetch(guest, http, "/test_mem_limit", "/tmp/gecko9_test_mem_limit", True)

        cases = [
            (
                "allocator_default",
                None,
                "/tmp/gecko9_test_allocator",
                "ALLOCATOR_TEST_PASS",
            ),
            (
                "limit_default",
                None,
                "/tmp/gecko9_test_mem_limit limit 402653184",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_unlimited",
                "0",
                "/tmp/gecko9_test_mem_limit limit 18446744073709551615",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_suffix_k",
                "64K",
                "/tmp/gecko9_test_mem_limit limit 65536",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_suffix_m",
                "1M",
                "/tmp/gecko9_test_mem_limit limit 1048576",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_suffix_g",
                "4G",
                "/tmp/gecko9_test_mem_limit limit 4294967296",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_whitespace_suffix",
                "' 2M '",
                "/tmp/gecko9_test_mem_limit limit 2097152",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_invalid_fallback",
                "bogus",
                "/tmp/gecko9_test_mem_limit limit 402653184",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "limit_overflow_fallback",
                "999999999999999999999M",
                "/tmp/gecko9_test_mem_limit limit 402653184",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "ceiling_4m_boundary",
                "4M",
                "/tmp/gecko9_test_mem_limit ceiling",
                "MEM_LIMIT_TEST_PASS",
            ),
            (
                "thread_oom_1m",
                "1M",
                "/tmp/gecko9_test_mem_limit thread_fail",
                "MEM_LIMIT_TEST_PASS",
            ),
        ]

        for name, env_value, command, expected in cases:
            if env_value is None:
                guest.cmd("rm -f /env/GECKO9_MAX_MEM", timeout=30)
            else:
                guest.cmd(
                    f"echo {env_value} > /env/GECKO9_MAX_MEM", timeout=30
                )
            start = time.monotonic()
            out = guest.cmd(
                f"if ({command}) echo GECKO9_CASE_RC0", timeout=180
            )
            elapsed = time.monotonic() - start
            print(f"=== CASE {name} env={env_value!r} elapsed={elapsed:.2f}s")
            print(out, end="" if out.endswith("\n") else "\n")
            ok = (
                check_output(name, expected, out)
                and "GECKO9_CASE_RC0" in out
            )
            if ok:
                passed += 1
                print(f"=== CASE_PASS {name}\n", flush=True)
            else:
                failed += 1
                print(f"=== CASE_FAIL {name}\n", flush=True)

        print(
            f"NATIVE_CC9_TEST_SUMMARY cases={len(cases)} passed={passed} "
            f"failed={failed}"
        )
        if failed == 0:
            print("NATIVE_CC9_TEST_PASS")
        else:
            print("NATIVE_CC9_TEST_FAIL")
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
