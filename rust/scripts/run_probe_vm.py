#!/usr/bin/env python3
"""Run the probe artifact inside the stock 9front VM harness.

Set RUST9_VM_DIR to the directory containing vm.py (default: ~/rust9-eval).
The artifact must already be served at http://10.0.2.2:18080/app (QEMU user
networking maps 10.0.2.2 to the host loopback interface).
"""
import os
import sys
import traceback
from pathlib import Path

VM_DIR = os.environ.get("RUST9_VM_DIR", str(Path.home() / "rust9-eval"))
sys.path.insert(0, VM_DIR)
from vm import VM  # noqa: E402

vm = VM(mem=1024, smp=2)


def run(line, timeout=180):
    print(f'\n>>> {line}', flush=True)
    out = vm.cmd(line, timeout=timeout)
    if isinstance(out, (bytes, bytearray)):
        out = out.decode('utf-8', 'replace')
    print(out.replace('\r', ''), flush=True)
    return out


try:
    vm.wait_for(b'bootargs is', 120)
    vm.send('\n')
    vm.buf.clear()
    vm.wait_for(b'term% ', 180)
    run('ip/ipconfig', 60)
    run('ip/ipconfig loopback /dev/null 127.1 /128', 60)
    run('hget http://10.0.2.2:18080/app > /tmp/app', 60)
    run('chmod +x /tmp/app', 30)
    run('ls -l /tmp/app', 30)
    run('/tmp/app', 60)
    run('echo PROBE_DONE', 30)
except Exception:
    print('\n=== EXCEPTION ===', flush=True)
    traceback.print_exc()
finally:
    vm.close()
