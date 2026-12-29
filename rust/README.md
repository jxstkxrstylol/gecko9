# Plan 9 Rust cross-build support

Linux-hosted cross-compilation of Rust crates to `x86_64-unknown-plan9`
(cc9 C ABI, stock 9front a.out).

## Contents

- `targets/x86_64-unknown-plan9.json` — custom target spec (uses `rust9-ld`
  from `PATH`; no host-specific paths).
- `libc/` — libc 0.2.191 source with Plan 9 support:
  - `src/lib.rs` selects the Plan 9 module for `target_os = "plan9"`.
  - `src/plan9.rs` declares the cc9 POSIX-shaped C ABI directly (not
    9space's `__p9_*` ABI and not native Plan 9 `libp9.a`).
  - Upstream dual-license notices are preserved in `LICENSE-MIT` and
    `LICENSE-APACHE`.
- `probe-crate/` — acceptance probe with a `build.rs`, a host-side
  proc-macro crate (`probe-macro`), and `libc::write` to stdout.
- `scripts/rust9-ld` — linker wrapper: `ld.lld` + `plan9.ld` + prebuilt cc9
  archives (`libcc9cxx.a`, `libcc9m.a`) + `elf2aout.py`.
- `scripts/plan9.ld`, `scripts/elf2aout.py` — cc9 linker script and
  ELF-to-Plan-9-a.out converter.
- `scripts/run_probe_vm.py` — runs the linked probe on the stock 9front VM.
- `logs/probe-vm.log` — recorded native run output from stock 9front.
- `crates/` — local patched copies of Firefox-vendored crates for Plan 9
  (upstream licenses preserved):
  - `crates/getrandom/` — getrandom 0.3.3 with a Plan 9 backend calling cc9
    `arc4random_buf`.
  - `crates/mio/` — mio 1.2.4 reusing the poll selector and pipe waker with
    Plan 9 cfg gates and cc9 API adaptations, including public
    `mio::unix::pipe` (enabled on Plan 9 with `OwnedFd`-based endpoints).
- `tests/getrandom-app/` — native getrandom test crate (empty fill,
  `fill`, `fill_uninit`, `u32`, `u64`, std error conversion).
- `logs/getrandom-vm.log` — recorded native run of `getrandom-test` on stock
  9front, ending in `GETRANDOM_TEST_PASS`.
- `tests/mio-app/` — native mio test crate (`Poll`, `Waker`, public
  `mio::unix::pipe` readiness/read/write, UDP loopback readiness/send/recv,
  connected TCP loopback readiness and read/write).
- `logs/mio-vm.log` — recorded native run of `mio-test` on stock 9front,
  ending in `MIO_TEST_PASS`.

## Prerequisites

Binaries and build output are intentionally not checked in.

- Host Rust toolchain `nightly-2026-07-01` (`1.98.0-nightly f46ec5218`) with
  `rust-src`, with the rust9 `std` overlay applied to that toolchain's
  `library/` directory.
- Prebuilt cc9 runtime archives: export `CC9` to a tree containing
  `lib/libcc9cxx.a` and `lib/libcc9m.a`.
- `rust/cc9/` tracks the cc9 runtime C source (`runtime/`), a SHA-256 manifest
  (`SOURCE.sha256`), pinned base archive hashes (`BASE.sha256`), and
  `build-runtime.sh`. Rebuild a runtime tree with:

  ```sh
  CC9_BASE=/path/to/pinned/cc9 ./rust/cc9/build-runtime.sh
  # output: rust/cc9/build/cc9; set CC9 to that path for test builds
  ```

  The script compiles the tracked runtime C objects (plus `signal_compat.c`)
  with clang and replaces them in a hash-verified copy of the base
  `libcc9cxx.a`. It also exports `posix_llvm.o`'s existing reaper routine as
  `cc9_register_child` (symbol rename only, `.text` checked identical).
  Non-runtime objects (libc++/libc++abi/libunwind, crt0, n9syscall, other
  posix_llvm code, ...) remain pinned by `BASE.sha256`.
- `ld.lld` and `python3` on `PATH` (override linker with `CC9_LLD`).
- For `scripts/run_probe_vm.py`: export `RUST9_VM_DIR` to the directory
  containing the `vm.py` harness and stock 9front ISO.

## Build the probe

Rustup/cargo defaults point under `$HOME/rust-9front-probe`; override
`RUSTUP_HOME`, `CARGO_HOME`, or `RUSTUP_TOOLCHAIN` as needed.

```sh
CC9=/path/to/cc9 ./rust/probe-crate/build.sh
```

Artifact: `rust/target/x86_64-unknown-plan9/release/app` (override with
`CARGO_TARGET_DIR`).

## Run natively on stock 9front

Serve the artifact on host loopback port 18080, then run the VM script:

```sh
mkdir -p /tmp/plan9-http
cp rust/target/x86_64-unknown-plan9/release/app /tmp/plan9-http/app
(cd /tmp/plan9-http && python3 -m http.server 18080 --bind 127.0.0.1) &
RUST9_VM_DIR=/path/to/vm-harness python3 rust/scripts/run_probe_vm.py
```

Expected line from `/tmp/app`:

```text
build.rs target=plan9 | proc-macro-expanded-on-host | libc::write on cc9
```

## Build and run a getrandom test

```sh
CC9=/path/to/cc9 ./rust/tests/getrandom-app/build.sh
cp rust/target/x86_64-unknown-plan9/release/getrandom-test /tmp/plan9-http/app
# Serve /tmp/plan9-http/app on 127.0.0.1:18080, then run scripts/run_probe_vm.py.
```

Expected final line:

```text
GETRANDOM_TEST_PASS
```

## Build and run a mio test

```sh
CC9=/path/to/cc9 ./rust/tests/mio-app/build.sh
cp rust/target/x86_64-unknown-plan9/release/mio-test /tmp/plan9-http/app
# Serve /tmp/plan9-http/app on 127.0.0.1:18080, then run scripts/run_probe_vm.py.
```

`scripts/run_probe_vm.py` also configures 9front's IPv4 loopback interface
(`ip/ipconfig loopback /dev/null 127.1 /128`), which stock 9front does not
bring up by default.

Expected final line:

```text
MIO_TEST_PASS
```

The test exercises `Poll`, `Waker`, public `mio::unix::pipe`
(`new`, `WRITABLE`/`READABLE` events, `write_all`/`read_exact`),
UDP loopback readiness and `send_to`/`recv_from`, listener readiness
(`TcpListener` registered with `READABLE`, idle check, readable event after
connect, then `accept`), and readiness/read/write on connected TCP loopback
streams. Listener readiness is provided by the tracked cc9 runtime
(`rust/cc9/runtime/net9.c` + `poll.c`): `poll()` on an announced TCP listener
uses a helper thread blocked in `/net/.../listen` to prefetch one pending
connection instead of starting the generic ctl-fd reader. cc9 `connect(2)` is
still synchronous even on nonblocking sockets.

Known Plan 9 pipe limitation: dropping one pipe end does not produce a
peer-close (`POLLHUP`) event on the other end with the current cc9 runtime,
because cc9's `pipe2` fds are bidirectional Plan 9 pipe descriptors. The test
therefore checks data readiness and transfer, not close notification.

Expected native output now includes:

```text
pipe_new_ok
pipe_writable_event_ok
pipe_set_nonblocking_ok
pipe_try_io_wouldblock_ok
pipe_write_ok
pipe_readable_event_ok
pipe_read_ok
udp_send_ok ...
udp_readable_event_ok
udp_recv_ok
listener_bound=... target=...
listener_idle_ok
tcp_connect_ok
listener_readable_event_ok
tcp_accept_ok peer=...
```

before the connected TCP stream checks and `MIO_TEST_PASS`.
