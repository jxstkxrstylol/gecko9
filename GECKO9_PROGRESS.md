# GECKO9 Progress Ledger

Persistent session log for Gecko9. New sessions append entries after the
previous ones; previous entries are not rewritten.

---

## Session 2026-12-29 — MIO public pipe + UDP native verification

### Session identification

- **Date and time:** 2026-12-29, started 00:06:51 CET (Europe/Berlin), ended approximately 00:27 CET.
- **Agent / model:** Freebuff CLI / DeepSeek V4.1 Flash High.
- **Working directory:** `/home/jxstkxrsty/gecko9`.
- **Git branch:** `master`.
- **Firefox source revision:** documented in `PORTING_NOTES.md` / `DEPENDENCY_MATRIX.md` as external checkout `/home/jxstkxrsty/firefox-878c1c96`, branch `pinned`, HEAD `878c1c96d85577adc5109424749cafb2035bdb83`, Firefox `164.0a1`. **Observation this session:** the checkout directory is not present in the filesystem now (only crate build logs under `/home/jxstkxrsty/rust-plan9-cross/firefox-crates/` still reference it). It was not re-cloned, per the task instructions. No Firefox source files were modified.

### Starting state

Verified before editing:

- `git status --short` was clean; HEAD was `48a436d` (`Port mio 1.2.4 to Plan 9 reusing poll(2) selector`), preceded by `da13379` (getrandom 0.3.3) and `b7c7d88` (cross-build target, patched libc, probe crate, VM log).
- `AGENTS.md` exists, 1034 lines, read completely.
- `GECKO9_PROGRESS.md` did not exist.
- Existing milestone work: `m0/`, `m1src/`, `m2/`, `m2b/`, `m2c/`, `m2d/`, `rust/` (custom target spec, patched `libc`, probe crate, local patched `getrandom` and `mio` crates, test apps, scripts, logs).
- Existing `mio` port (commit `48a436d`): poll selector/waker on `x86_64-unknown-plan9`; TCP loopback readiness test passed natively (`rust/logs/mio-vm.log` ended in `MIO_TEST_PASS`). Documented limitations: no listening-socket readiness through cc9 `poll`, synchronous `connect(2)`, public `mio::unix::pipe` disabled, UDS disabled.
- External build substrate (not part of this Git repository): `CC9=/home/jxstkxrsty/rust-plan9-cross/cc9` with prebuilt `lib/libcc9cxx.a` and `lib/libcc9m.a`; cc9 runtime reference sources at `/home/jxstkxrsty/rust-plan9-cross/ref/cc9/runtime/`; Rust toolchain `nightly-2026-07-01` under `/home/jxstkxrsty/rust-9front-probe/` with the rust9 std overlay; VM harness `/home/jxstkxrsty/rust9-eval/vm.py` and ISO `/home/jxstkxrsty/rust9-eval/9front-rust9-vm.iso`.
- No live 9front VM or HTTP server was assumed running; both were started for this session's native test and stopped afterward.

### New discoveries

1. **Public pipe can be built without `File` raw-fd conversions.** The rust9 Plan 9 std overlay exposes `std::os::fd::OwnedFd` (with `FromRawFd`/`AsRawFd`/`AsFd`/`IntoRawFd`) even though `std::fs::File` still lacks `FromRawFd`/`AsFd`. Therefore `mio::unix::pipe` on Plan 9 can own an `OwnedFd` directly and call cc9 `read(2)`/`write(2)`/`fcntl(2)`.
2. **cc9 public pipe close semantics are limited.** A native check where the sender end was dropped and the receiver waited for `event.is_read_closed()` (`POLLHUP`) timed out. Reference `ref/cc9/runtime/poll.c:799` shows `pipe2` uses `n9_pipe` and returns two Plan 9 pipe descriptors; those are bidirectional, and closing one descriptor does not deliver EOF/POLLHUP to the other. This check was removed from the committed test; data readiness/read/write and nonblocking behavior are tested and pass. This is a cc9 runtime limitation, not a mio selector bug.
3. **UDP readiness and transfer already work through the existing Plan 9/cc9 path.** `mio::net::UdpSocket::bind` + `Poll` `WRITABLE`/`READABLE` events + `send_to`/`recv_from` over IPv4 loopback passed natively (`udp_send_ok`, `udp_readable_event_ok`, `udp_recv_ok`). cc9 `net9.c` UDP bind uses `/net/udp` announce + `headers` mode, and the poll emulation reports readiness from the data fd ring.
4. **cc9 runtime reference source confirms the poll/listen and connect limits.**
   - `ref/cc9/runtime/net9.c` header and `connect()` implementation: connect is synchronous because the `/net` ctl write sleeps until the connection leaves `Connecting`; no nonblocking `EINPROGRESS` path.
   - `ref/cc9/runtime/net9.c` `accept()` opens `/net/tcp/N/listen` blocking; `ref/cc9/runtime/poll.c` has no `/net` listen-file readiness bridge.
   - 9front kernel `devip.c` (`Qlisten` open) sleeps on `&cv->listenr` until a connection arrives, so a nonblocking listener-readiness helper cannot be made by simply passing `O_NONBLOCK` to that open.
5. **cc9 runtime source is available only as a reference tree here.** `/home/jxstkxrsty/rust-plan9-cross/ref/cc9/runtime/` has C runtime sources and headers, but no build system/compiler; the actual `cc9/lib` directory contains only prebuilt archives and `host/elf2aout.py`. Changes to `poll.c`/`net9.c` are not reproducible from this repository yet. No external cc9 files were modified this session.

### New implementation

**Main task:** Enable the public `mio::unix::pipe` API on Plan 9 in the local patched mio 1.2.4 crate, exercising the previously disabled `os-ext` pipe API. Also extend the native mio test to cover UDP readiness and data transfer (existing Plan 9-gated UDP path, previously untested in this test app).

**Files modified:**

- `rust/crates/mio/src/sys/unix/pipe.rs`
  - Appended a `#[cfg(target_os = "plan9")] cfg_any_os_ext!` block implementing public `new()`, `Sender`, `Receiver` over `IoSource<OwnedFd>`.
  - `Sender`/`Receiver` implement `event::Source`, `AsRawFd`, `AsFd`, `FromRawFd`, `IntoRawFd`, `From<OwnedFd>`, and `From<Sender/Receiver> for OwnedFd`.
  - `Sender` implements `Write` for `Sender` and `&Sender` using `libc::write` through `IoSource::do_io`; `Receiver` implements `Read` for `Receiver` and `&Receiver` using `libc::read`.
  - `set_nonblocking` uses `libc::fcntl(F_GETFL/F_SETFL)` and `O_NONBLOCK` for Plan 9; `try_io` delegates to `IoSource::do_io`.
  - `new()` uses the existing `new_raw()` (`pipe2(O_CLOEXEC | O_NONBLOCK)` on Plan 9).
  - `From<ChildStdin>`, `From<ChildStdout>`, `From<ChildStderr>` conversions are intentionally not provided on Plan 9 because the std overlay does not expose raw-fd conversions for those types.
- `rust/crates/mio/src/lib.rs`
  - Removed `#[cfg(not(target_os = "plan9"))]` from `pub mod unix::pipe`, so `mio::unix::pipe::{new, Sender, Receiver}` is available on Plan 9 when the `os-ext` feature is enabled.
- `rust/tests/mio-app/src/main.rs`
  - Added public pipe test using tokens `PIPE_RECV`/`PIPE_SEND`:
    - `pipe::new()`
    - register receiver `READABLE`, sender `WRITABLE`
    - wait for sender writable
    - round-trip `set_nonblocking(false)` / `set_nonblocking(true)`
    - `try_io` on empty nonblocking receiver returns `WouldBlock`
    - `write_all(b"pipe")`, wait receiver readable, `read_exact`, compare bytes
    - deregister both ends
  - Added UDP loopback test using tokens `UDP_A`/`UDP_B`:
    - bind two `mio::net::UdpSocket`s on `127.0.0.1:0`
    - register `READABLE | WRITABLE`
    - wait receiver writable, `send_to(b"udp")`, wait receiver readable, `recv_from`, check payload
    - deregister both sockets
  - Kept all existing `Poll`, `Waker`, TCP connect/accept/readiness/ping-pong checks unchanged.
- `rust/logs/mio-vm.log`
  - Replaced with the new native run output (45 lines; includes pipe and UDP lines and `MIO_TEST_PASS`).
- `rust/README.md`
  - Updated crate list, test description, and expected native output; documented the Plan 9 pipe peer-close limitation and that UDP is now tested.
- `rust/crates/README.md`
  - Updated mio 1.2.4 notes: public pipe enabled, `OwnedFd` design, `set_nonblocking`/conversions, omitted child-stdio conversions, peer-close limitation, UDP coverage.

**Files created:**

- `GECKO9_PROGRESS.md` (this ledger).

**Not modified:**

- No Firefox upstream file was modified.
- No external cc9 file, std overlay file, or toolchain file was modified.
- No commit or push was made.

**Dependencies affected:**

- Local patched `mio 1.2.4` (`rust/crates/mio/`), Plan 9 target only for the new public pipe block.
- `rust/libc/src/plan9.rs` was not changed; existing declarations (`read`, `write`, `fcntl`, `F_GETFL`, `F_SETFL`, `O_NONBLOCK`, `pipe2`) were sufficient.
- `cc9` archives were used unchanged as the target runtime.
- Version/dependency status: no new external dependency added.

**Status:** IMPLEMENTED, BUILT, TESTED, NATIVE_TESTED for the pipe and UDP test paths.

### Build results

Command run from `/home/jxstkxrsty/gecko9`:

```sh
CC9=/home/jxstkxrsty/rust-plan9-cross/cc9 ./rust/tests/mio-app/build.sh
```

Result: success. Output (last lines):

```text
   Compiling mio-test v0.0.0 (/home/jxstkxrsty/gecko9/rust/tests/mio-app)
warning: linker stderr: .../mio_test-ed8870ff24d0ef4b: 726193 bytes  text=551968 data=1864 bss=273104056 syms=172321 entry=0x20b660
warning: `mio-test` (bin "mio-test") generated 1 warning
    Finished `release` profile [optimized] target(s) in 0.64s
```

Artifact: `rust/target/x86_64-unknown-plan9/release/mio-test` (ignored build output, not committed). The only warning is the linker wrapper's size report emitted as a `linker_messages` warning; no compile or link errors.

Earlier iterations in this session:
- First build failed with duplicate `io`/`RawFd` imports in `pipe.rs`; fixed by removing the duplicate imports from the Plan 9 block.
- A temporary close-event test compiled but failed natively (`timeout waiting for pipe receiver closed event`); that assertion was removed after confirming the cc9 bidirectional-pipe cause. The final committed test passes.

### Test results

Native run command (host Linux, QEMU stock 9front VM; host loopback HTTP server serving artifact as `/app` on port 18080):

```sh
mkdir -p /tmp/plan9-http
cp rust/target/x86_64-unknown-plan9/release/mio-test /tmp/plan9-http/app
(cd /tmp/plan9-http && python3 -m http.server 18080 --bind 127.0.0.1 &)
RUST9_VM_DIR=/home/jxstkxrsty/rust9-eval python3 rust/scripts/run_probe_vm.py
```

VM environment: stock 9front VM harness (`rust9-eval/vm.py`, `mem=1024`, `smp=2`, ISO `/home/jxstkxrsty/rust9-eval/9front-rust9-vm.iso`), serial console; guest ran `/tmp/app` after `ip/ipconfig` and `ip/ipconfig loopback /dev/null 127.1 /128`; artifact downloaded with `hget http://10.0.2.2:18080/app`.

Actual guest output (also saved in `rust/logs/mio-vm.log`):

```text
poll_new_ok
waker_event_ok
pipe_new_ok
pipe_writable_event_ok
pipe_set_nonblocking_ok
pipe_try_io_wouldblock_ok
pipe_write_ok
pipe_readable_event_ok
pipe_read_ok
udp_send_ok target=127.0.0.1:46049
udp_readable_event_ok
udp_recv_ok
listener_bound=[::]:63605 target=127.0.0.1:63605
tcp_connected peer=127.0.0.1:40249
client_writable_event_ok
server_readable_event_ok
server_read_ping_ok
client_readable_event_ok
client_read_pong_ok
MIO_TEST_PASS
```

Host script also printed `PROBE_DONE` after the guest command. Exit status was 0. All checks passed; no regression in the existing TCP/Waker checks.

### Native 9front verification

**YES — native 9front execution occurred.** The cross-compiled `mio-test` a.out was downloaded over HTTP into the stock 9front QEMU guest and executed as `/tmp/app`; the guest printed the pipe, UDP and TCP checks and `MIO_TEST_PASS`. This is not a Linux-only test. The exact output is recorded in `rust/logs/mio-vm.log`.

### Remaining limitations

1. **Listening-socket readiness is still not bridged by cc9 `poll`.** The test still accepts synchronously before registering connected streams. Fixing this requires a change in the cc9 runtime (`/net` listen-file readiness or an equivalent pending-connection path) or a Plan 9-specific acceptor design in mio; neither was done in this session.
2. **`connect(2)` remains synchronous** in cc9 `net9.c` even for nonblocking sockets; mio `TcpStream::connect` does not produce an asynchronous `EINPROGRESS` readiness path yet.
3. **Pipe peer-close (`POLLHUP`/`is_read_closed`) is not delivered** with current cc9 `pipe2` fds because the underlying Plan 9 pipe is bidirectional and closing one end does not cause EOF on the other end. Data readability/writability, write/read, `set_nonblocking`, and `try_io` `WouldBlock` work and are tested.
4. **`From<ChildStdin/ChildStdout/ChildStderr>` for public pipe types is absent on Plan 9** because the std overlay lacks the corresponding raw-fd conversions for child stdio types. Adding std `File` raw-fd conversions is a prerequisite for API parity and for some crates (e.g. `socket2`-adjacent code).
5. **Unix-domain sockets remain disabled** in mio on Plan 9; no native equivalent tested or implemented.
6. **UDP test is IPv4 loopback only.** Multicast/broadcast/nonblocking UDP option paths in std/cc9 remain unverified; std Plan 9 returns `Unsupported` for several options.
7. **cc9 runtime is external and not reproducible from this repository.** `rust-plan9-cross/ref/cc9/runtime` is reference source only; `libcc9cxx.a`/`libcc9m.a` are prebuilt. Any change to `poll.c`/`net9.c` would need a pinned build recipe before it can be claimed as project progress.
8. **Firefox checkout is absent in the current filesystem**, so no real Firefox crate build or Firefox source integration was tested this session. The revisions above are from the repository documentation and prior logs.
9. No full Firefox/Gecko build, NSPR, mozglue, XPCOM, SpiderMonkey initialization, graphics, TLS, or browser UI work was attempted.

### Next tasks (dependency order)

1. **Make the cc9 runtime reproducible and tracked.** Pin/build `libcc9cxx.a`/`libcc9m.a` from a source tree (including `poll.c`, `net9.c`, `fs.c`) with exact compiler flags/hashes, or vendor the needed runtime source patch in the repository. This is a prerequisite for changing the poll/net behavior below.
2. **Add listening-socket readiness for mio/TcpListener.** Extend cc9's poll/net layer (or an explicitly designed Plan 9 listener adapter) to make `/net/tcp/N/listen` readiness observable, then register `mio::net::TcpListener` with `READABLE` and test async accept natively on 9front (no synchronous accept before registering).
3. **Implement/test asynchronous connect semantics.** Teach cc9 `/net` connect to return `EINPROGRESS` on nonblocking sockets and report completion/errors through poll writability and `SO_ERROR`; add a native mio connect-readiness/error test.
4. **Fill std raw-fd gaps.** Add `FromRawFd`/`AsFd`/`IntoRawFd` (and `From<OwnedFd>`) for Plan 9 `std::fs::File`, plus child-stdio raw-fd conversions, in the rust9 std overlay; then enable `mio::unix::pipe`'s `From<Child*>` conversions and re-test.
5. **Port the next Firefox-locked crate (`socket2 0.6.3`).** Audit its `src/sys/unix.rs` against cc9's BSD socket layer and the rust9 std overlay; add Plan 9 cfg/backend paths for socket options actually needed by Firefox, plus a native 9front test. After that, restore/pin a Firefox checkout and run targeted real-crate builds that consume these facilities.

### Git state (end of session)

Modified tracked files:

```text
 M rust/README.md
 M rust/crates/README.md
 M rust/crates/mio/src/lib.rs
 M rust/crates/mio/src/sys/unix/pipe.rs
 M rust/logs/mio-vm.log
 M rust/tests/mio-app/src/main.rs
```

Untracked file:

```text
?? GECKO9_PROGRESS.md
```

- No commit was created. No push was made. No destructive Git command was used.
- Build output under `rust/target/` is ignored and not part of the working-tree change set.
- The external CC9 tree and QEMU VM/harness are outside the repository and were not modified.

---

## Session 2026-12-29 (continued) — Item 1: reproducible cc9 runtime rebuild

### Session identification

- **Date and time:** 2026-12-29, continued after commit `16ae85a`.
- **Agent / model:** Freebuff CLI / DeepSeek V4.1 Flash High.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`.

### Starting state

- HEAD `16ae85a` committed the public mio pipe and native UDP test work.
- cc9 runtime was only available as reference source under `/home/jxstkxrsty/rust-plan9-cross/ref/cc9/runtime/` and prebuilt archives under `/home/jxstkxrsty/rust-plan9-cross/cc9/lib/`; no in-repo build path existed.

### New discoveries

- The reference cc9 runtime C source compiles with host clang 18 using `-target x86_64-unknown-none-elf -ffreestanding -fno-stack-protector -fno-pic -fno-pie -O2 -nostdlib -I include`. `fs.c` uses `__thread`, so `-femulated-tls` is required to match the base archive (`__emutls_v.*`/`__emutls_get_address`). `-fasynchronous-unwind-tables` produces `.eh_frame` records like the prebuilt objects.
- `libcc9cxx.a` contains 84 objects. The tracked runtime snapshot covers 9 C files (`fs`, `net9`, `netcompat`, `n9libc`, `poll`, `printf`, `pthread`, `shm9`, `stdio`). The remaining objects (libc++/libc++abi/libunwind, `crt0`, `n9syscall`, `posix_llvm`, `setjmp`, etc.) have no source in that snapshot and remain pinned by the base archive SHA-256 hash.
- The tracked `n9libc.c` signal() expects `cc9_signal_install()`, but the pinned base `posix_llvm.o` is older and does not export it (it exports `cc9_set_sigh()` and its `sigaction()` calls `cc9_set_sigh()`). A first rebuild attempt failed at link with `undefined symbol: cc9_signal_install`. A tracked `runtime/signal_compat.c` shim now implements `cc9_signal_install()` through the base `sigaction()` so the shared handler table behavior is preserved.
- Other unresolved symbols found in the new runtime objects are satisfied by the base archive/linker/libm: math functions (`exp`, `floor`, `pow`, ...) come from `libcc9m.a`; `end` comes from `plan9.ld`; `gpu9_ioctl` is a weak reference in `fs.c`.
- Base archive SHA-256 pins: `libcc9cxx.a` = `f6aa6154ac598bf765f2a24a8e739e7d923d8a12b462997b19aa9e8fe1d87908`, `libcc9m.a` = `cd8ece37220ee5da85ad57e8f007a10c28008da34980527215aa1a4e67517431`.

### New implementation

- Copied pinned cc9 runtime source into `rust/cc9/runtime/` (76 reference files) and generated `rust/cc9/SOURCE.sha256`.
- Added `rust/cc9/BASE.sha256` with the base archive hashes.
- Added `rust/cc9/runtime/signal_compat.c` (tracked compatibility shim for the base archive's missing `cc9_signal_install`).
- Added `rust/cc9/build-runtime.sh`:
  - verifies `SOURCE.sha256` and `BASE.sha256`;
  - compiles the 9 runtime .c files plus `signal_compat.c` with clang for `x86_64-unknown-none-elf`;
  - copies the base archive tree and replaces runtime members with `ar rcsD` (preserves member order; archive has 85 members after adding `signal_compat.o`);
  - outputs a usable cc9 tree (default `rust/cc9/build/cc9`).
- Added `rust/cc9/README.md`; updated `rust/README.md` prerequisites; added `/rust/cc9/build/` to `.gitignore`.

**Status:** IMPLEMENTED, BUILT, NATIVE_TESTED (rebuilt runtime used to link and run the existing native MIO test).

### Build results

Initial attempt (failed link): `undefined symbol: cc9_signal_install` referenced by `n9libc.o:(signal)`. Fixed with `signal_compat.c` shim.

Final commands:

```sh
cd /home/jxstkxrsty/gecko9
CC9_BASE=/home/jxstkxrsty/rust-plan9-cross/cc9 ./rust/cc9/build-runtime.sh
rm -f rust/target/x86_64-unknown-plan9/release/mio-test rust/target/x86_64-unknown-plan9/release/deps/mio_test-*
CC9=/home/jxstkxrsty/gecko9/rust/cc9/build/cc9 ./rust/tests/mio-app/build.sh
```

Result: script exit 0; output `libcc9cxx.a` SHA-256 `060b284ac739541c99170a32a8b95eabca13dfcd7576d693aaea8bf80eb014d2`; `mio-test` linked (739251 bytes) and `Finished release profile`.

### Test results / native verification

The `mio-test` binary linked against the rebuilt cc9 runtime was downloaded into stock 9front VM and executed. Guest output included all pipe, UDP, and TCP checks and ended with `MIO_TEST_PASS`; host script printed `PROBE_DONE`. This is **NATIVE_TESTED** on stock 9front. Log: `/tmp/mio-vm-cc9rebuilt.log` (session temp; exact lines matched the committed `rust/logs/mio-vm.log` checks).

### Remaining limitations

- The rebuild covers the 9 runtime C files plus `signal_compat.c`; C++ runtime, `crt0`, `n9syscall`, `posix_llvm` and other support objects are not rebuildable from this snapshot and depend on the hash-pinned base archive.
- Compiler is host `clang` (18.1.3 here), while base archive objects record clang 22.1.8; runtime behavior was tested with the rebuilt objects and passed.
- Listener readiness and sync connect limits remain (next item).

---

## Session 2026-12-29 (continued) — Item 2: real listening-socket readiness

### Session identification

- **Date and time:** 2026-12-29, continued after commit `f98ea17`.
- **Agent / model:** Freebuff CLI / DeepSeek V4.1 Flash High.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`.

### Starting state

- HEAD `f98ea17` added the pinned cc9 runtime source and rebuild script.
- Native `mio-test` passed with the rebuilt cc9 runtime, but TCP still used the synchronous `listener.accept()` workaround before registering connected streams.

### New discoveries

- 9front's `/net/tcp/N/listen` file has no nonblocking readiness interface: `open` blocks in `devip.c` `Qlisten` on `sleep(&cv->listenr, ...)` until an incoming connection is queued, then returns the new connection's ctl fd.
- Treating the listener's ctl fd as a generic poll fd is wrong: the generic cc9 poll reader thread `pread`s the ctl file (status text) rather than listening for connections.
- Writing `hangup` to the announced listener ctl triggers 9front `tcphangup` -> `localclose`, which calls `wakeup(&s->listenr)` and `qhangup(s->rq)` so a blocked `listen` open returns `"listen hungup"`.
- A prefetch helper thread plus one pending-connection slot in cc9 is sufficient for level-triggered readiness: while a connection is prefetched `poll()` reports `POLLIN`; after `accept()` pops it, the helper blocks in `/net/tcp/N/listen` again to fetch the next connection. Additional callers remain in the kernel listen backlog.

### New implementation

- `rust/cc9/runtime/net9.c`:
  - Added per-listener `cc9_listener` state with a refcount, one pending connection slot, and helper thread `listener_accept_main` that blocks in `/net/tcp/N/listen`, reads the new conn number, opens `/net/tcp/M/data`, and queues the data/listen fds.
  - Added `cc9_net_listener_poll(fd)` returning `-1` for non-listeners, `0` for a listener with no pending connection, and `1` when pending; starts the helper lazily on first poll.
  - Updated `accept()` to consume a prefetched pending connection, wake the helper via the `go` semaphore, and return `EAGAIN` for `O_NONBLOCK` listeners when no connection is pending (or `ECONNABORTED` after close).
  - Updated `cc9_net_onclose()`/`listener_close()` to mark the listener dead, wake waiters, send `hangup` to the ctl (before the fd is closed), close any prefetched connection fds, and release references safely.
- `rust/cc9/runtime/poll.c`:
  - Exported `cc9_poll_wake()` for the net listener helper.
  - In `poll()`'s `POLLIN` path, calls `cc9_net_listener_poll(fd)` first; for a TCP listener it reports readiness from the pending slot and skips the generic ctl-fd reader thread. Non-listeners use the original ring path unchanged.
- `rust/tests/mio-app/src/main.rs`:
  - Registers `TcpListener` with `LISTENER`/`READABLE`, checks it is not readable before any connect (`listener_idle_ok`), connects, waits for the listener readable event (`listener_readable_event_ok`), then calls `accept()` (`tcp_accept_ok`) and deregisters the listener. Removed the synchronous accept-before-register workaround.
- Updated `rust/cc9/SOURCE.sha256` for changed runtime sources and updated docs/log.

**Status:** IMPLEMENTED, BUILT, NATIVE_TESTED.

### Build results

```sh
cd /home/jxstkxrsty/gecko9
CC9_BASE=/home/jxstkxrsty/rust-plan9-cross/cc9 ./rust/cc9/build-runtime.sh
rm -f rust/target/x86_64-unknown-plan9/release/mio-test rust/target/x86_64-unknown-plan9/release/deps/mio_test-*
CC9=/home/jxstkxrsty/gecko9/rust/cc9/build/cc9 ./rust/tests/mio-app/build.sh
```

Result: runtime build exit 0; output `libcc9cxx.a` SHA-256 `aab230a9ea3ccd873314a2951b292d923eb1e9a6ae6e24eeb2e08f9b7cd8693b`; `mio-test` linked (744691 bytes) and `Finished release profile`.

### Test results / native verification

The `mio-test` binary linked against the rebuilt cc9 runtime was downloaded to the stock 9front QEMU VM and executed. Guest output:

```text
listener_bound=[::]:49396 target=127.0.0.1:49396
listener_idle_ok
tcp_connect_ok
listener_readable_event_ok
tcp_accept_ok peer=127.0.0.1:43096
client_writable_event_ok
server_readable_event_ok
server_read_ping_ok
client_readable_event_ok
client_read_pong_ok
MIO_TEST_PASS
```

Host script printed `PROBE_DONE` and exited 0. Full log: `rust/logs/mio-vm.log`.

### Remaining limitations

- Listener readiness is implemented for TCP stream listeners only. The helper keeps one prefetched connection; extra connections stay in the kernel listen backlog and are fetched after each accept. If two connections are queued, a second nonblocking accept immediately after draining the first slot can return `EAGAIN` until the helper fetches the next connection.
- `connect(2)` remains synchronous even on nonblocking sockets; pollable connect completion/`SO_ERROR` is still next-session item 3.
- Pipe peer-close (`POLLHUP` after dropping the other pipe end) is still not reported by cc9 `pipe2`.
- Unix-domain sockets remain disabled (no Plan 9 `std::os::unix::net`).
- The cc9 runtime rebuild still depends on the hash-pinned base archive for non-C runtime objects.

---

## Session 2026-12-29 (continued) — SpiderMonkey JS shell built and run natively on stock 9front

### Session identification

- **Date and time:** 2026-12-29, continuing after commit `f98ea17`; JS shell port work spans commits `fbd2d8c` through the final fix in this session.
- **Agent / model:** OpenCode / DeepSeek V4.1 Flash.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`.
- **Firefox source checkout:** `/home/jxstkxrsty/firefox-878c1c96`, baseline `878c1c96d85577adc5109424749cafb2035bdb83` (Firefox `164.0a1`), downstream HEAD `984f47e5d29a02e165a70caee36f5b86134de077`.
- **Host / target:** Linux Mint x86_64 host; target `x86_64-unknown-plan9` (cc9 C/C++ runtime, stock 9front a.out executable).

### Build progression

The JS shell porting work was recorded in commits and `js/logs/build-*.log`, but had not yet been entered in this ledger. Verified state:

- `js/cc9-clang`, `js/cc9-clang++`, `js/cc9-common.sh`, `js/host-clang`, `js/host-clang++`, and `js/rustc-plan9` provide target compiler and Rust wrappers; `js/libcxx-site/__config_site` provides the libc++ site config.
- Configure succeeded with target `x86_64-unknown-plan9` (`js/logs/configure-7.log`); `XP_PLAN9` and `XP_UNIX` are both defined in `js/obj-plan9/js/src/js-confdefs.h`. Configure was not rerun for this fix.
- Downstream Firefox patches created and applied (tracked in `patches/`):
  - `0001-add-plan9-target.patch` — add `Plan9` OS/kernel target to configure and preprocessor checks.
  - `0002-rust-plan9-target.patch` — accept the custom JSON Rust target for `Plan9`.
  - `0003-getrandom-libc-plan9.patch` — Plan 9 backends for vendored `getrandom` and `libc`.
  - `0004-plan9-native-stack.patch` — use cc9 `pthread_get_stackaddr_np` for native stack base.
  - `0005-plan9-in-tree-zlib.patch` — use in-tree zlib instead of missing system zlib headers.
  - `0006-plan9-timestamp-no-syscall-header.patch` — guard Linux-only `<sys/syscall.h>` in `TimeStamp_posix.cpp`.
  - `0007-plan9-skip-mozalloc-abort-override.patch` — skip Linux `abort` override to avoid duplicate symbol.
  - `0008-plan9-skip-pure-virtual-override.patch` — skip `__cxa_pure_virtual` override to avoid duplicate symbol.
  - `0009-plan9-gc-memory-aligned-pages.patch` — new this session; Plan 9 GC memory mapping fix (below).
- `js/rustc-plan9` defaults the Plan 9 target to `-C panic=abort`, matching the built abort std sysroot (`js/logs/rust-std-abort-build.log`).
- `rust/cc9/build-runtime.sh` exports the pinned `posix_llvm.o` reaper routine as `cc9_register_child` (symbol rename only, `.text` verified unchanged) so Rust std raw-rfork `Command::spawn` can register children with cc9's waiter; this let the shell link at build 11.
- Direct shell linking succeeds via `make -C js/obj-plan9/js/src/shell -j4`; full `make -C js/obj-plan9 -j4` is not clean yet (deferred test/shared-library errors below).

### Root cause of the native runtime crash

`CONFIRMED` from debug runtime traces and disassembly:

- cc9's `mmap`/`munmap` (`posix_llvm.o`) are malloc-backed shims: anonymous `mmap` returns `malloc(length + 1)` (not page- or chunk-aligned), and `munmap` calls `free(addr)`.
- SpiderMonkey's `js::gc::MapAlignedPages` expects page-granular mappings. Because the shim returned an unaligned malloc pointer for a 1 MiB-aligned GC chunk, `MapAlignedPagesSlow` trimmed the prefix and suffix with `UnmapInternal`/`munmap`; the suffix call passed a page-aligned **interior** pointer (e.g. `0x13b00000`). cc9 `munmap` called `free()` on that interior pointer, whose preceding word was zero, inserting bogus zero-size blocks into the K&R free list and corrupting it. The crash in `free_u` was downstream of that corruption.

Additional allocator hardening (`OBSERVED` by source inspection; not the crash observed in the trace):

- `n9libc.c`'s `free_u` assumed `kr_freep` had been initialized by `malloc_u`. `aligned_alloc` allocates through `malloc`, which can be served by the bump/class arenas without ever calling `malloc_u`; freeing such an aligned block via the sentinel path before any K&R allocation would enter `free_u` with `kr_freep == 0`. `free_u` now seeds `kr_base`/`kr_freep` when null, matching `malloc_u`'s initialization. Temporary debug logging used for the trace was removed; the retained change is only the initialization seed.

### New implementation

- `patches/0009-plan9-gc-memory-aligned-pages.patch` (applied and committed in Firefox checkout as `984f47e5d2`):
  - `js/src/gc/Memory.cpp`: add an `XP_PLAN9` branch to `MapAlignedPages` using `posix_memalign(&region, alignment, length)`, zeroing the region with `memset`, and calling `RecordMemoryAlloc(length)`; `UnmapInternal` releases regions with `free(region)`; `ProtectMemory` is a no-op on Plan 9 because cc9/Plan 9 userspace has no page-protection call.
  - `js/src/gc/BufferAllocator.cpp`: disable `shrinkLarge` on `XP_PLAN9` (same limitation as Windows: cannot unmap the tail of a malloc-backed aligned mapping).
- `rust/cc9/runtime/n9libc.c`: seed `kr_base.s.ptr`/`kr_freep` in `free_u` when null; `rust/cc9/SOURCE.sha256` updated to the clean source hash.
- `js/logs/build-12.log` (seed-only build) and `js/logs/build-13.log` (final build) added; `js/logs/vm-js-shell.log` records the native run.

### Build results

Commands run from `/home/jxstkxrsty/gecko9` (build 13):

```sh
CC9_BASE=/home/jxstkxrsty/rust-plan9-cross/cc9 ./rust/cc9/build-runtime.sh
make -C js/obj-plan9/js/src/gc -j4
make -C js/obj-plan9/js/src/build libjs_static.a -j4
make -C js/obj-plan9/js/src/shell -j4
```

Result: **BUILT**, all commands exit 0.

- `rust/cc9/build-runtime.sh` compiled the tracked runtime with host clang 18.1.3 (`SOURCE.sha256` and `BASE.sha256` verified); output `libcc9cxx.a` SHA-256 `8cadec1e3f3d54d7a5ee3ff5a1e4f702071f18a5ddc85f51a494d8e51d715e5b`, `libcc9m.a` hash unchanged `cd8ece37220ee5da85ad57e8f007a10c28008da34980527215aa1a4e67517431`.
- Shell artifact: `js/obj-plan9/dist/bin/js`, 44,158,038 bytes, SHA-256 `9c15d53ea929ba2d7ee0abf30d5ff14107df6fb2c86f5887496cb05b637f1268`, `text=37665088 data=518848 bss=273319312 entry=0xac4c20`.
- Only new compile warning is unused `MapAlignedPagesRandom` in `Memory.cpp` on Plan 9; no errors.

### Native 9front verification

**NATIVE_TESTED.** The shell was downloaded into a stock 9front QEMU VM (`mem=1024`, `smp=2`; `/home/jxstkxrsty/rust9-eval/vm.py`, ISO `/home/jxstkxrsty/rust9-eval/9front-rust9-vm.iso`) over HTTP and executed as `/tmp/js`. Guest output from stock 9front:

```text
>>> /tmp/js -e 'print(1+1)'
2
>>> /tmp/js -e 'print("hello")'
hello
>>> echo 'print(1+1)' | /tmp/js
2
>>> echo 1+1 | /tmp/js -i
js> 1+1
2
js>
```

Non-interactive `echo 1+1 | /tmp/js` executes the stdin input as a script and does not print a script completion value, which is normal SpiderMonkey shell behavior; the requested `1+1` result `2` is produced by `-e 'print(1+1)'`, by a script using `print(1+1)`, or by interactive stdin (`-i`).

Stress/feature check `/tmp/test.js` executed in the same VM:

```text
2
HELLO
true
{"a":1,"b":[2,3]}
50000
gc ok
```

This exercises arithmetic, string methods, RegExp, JSON, 50,000 mixed object/property allocations, explicit `gc()`, and normal script execution. Log: `js/logs/vm-js-shell.log`; full session logs kept under `/tmp/opencode/js-vm-14.log` and `/tmp/opencode/js-vm-15.log`.

### Remaining limitations

- Only the JS shell target was built and tested. Full-tree builds still hit deferred non-shell errors from build 7: undeclared `open_memstream` in `js/src/jsapi-tests/testPrintError.cpp` and undeclared `caddr_t` in `mfbt/tests/TestPoisonArea.cpp`; shared-library link previously had undefined `main` (build 9). These were not addressed.
- JIT is disabled (`JS_CODEGEN_NONE=1` / `--disable-jit`); JIT, Wasm executable memory, and related code paths are not validated.
- Plan 9 has no `mprotect` equivalent in this cc9 runtime, so GC `ProtectPages`/`UnprotectPages` are no-ops and guard-page enforcement is not available.
- `BufferAllocator::shrinkLarge` is disabled on Plan 9; large buffers do not shrink in place.
- `AllocateMappedContent`/`DeallocateMappedContent` still rely on the cc9 file-backed `mmap` shim and were not exercised by this shell test; file-backed mapping semantics on Plan 9 remain unverified.
- cc9 `aligned_alloc`/big-block malloc rounding means aligned 1 MiB GC chunks may consume more virtual/heap memory than their requested size; no memory measurement was taken in this session.
- Full browser/Gecko embedding, XPCOM startup, NSPR, networking, TLS, widget/graphics, and process multi-process paths remain outside this step.

### Git state (end of session)

- Gecko9 changes committed on `master` (not pushed): `patches/0009-plan9-gc-memory-aligned-pages.patch`, `rust/cc9/runtime/n9libc.c`, `rust/cc9/SOURCE.sha256`, `js/logs/build-1.log`, `js/logs/build-7.log`, `js/logs/build-12.log`, `js/logs/build-13.log`, `js/logs/vm-js-shell.log`, and this ledger entry.
- Firefox checkout commit `984f47e5d2` (`Use aligned malloc mappings for GC on Plan9`), not pushed.
- Pre-existing untracked logs `js/logs/build-1.log` and `js/logs/build-7.log` were preserved untouched (not deleted or modified) and added to this commit so the referenced build evidence is tracked.

---

## Session 2026-12-30 — Patch 0010 cleanup fix, fresh JS test subsets, OOM and GC page-backend audit

### Session identification

- **Date:** 2026-12-30 (CET).
- **Agent / model:** OpenCode / DeepSeek V4.1 Flash.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`; start HEAD `10dd992`.
- **Firefox checkout:** `/home/jxstkxrsty/firefox-878c1c96`, base revision `878c1c96d85577adc5109424749cafb2035bdb83` (Firefox `164.0a1`), downstream HEAD `984f47e5d29a02e165a70caee36f5b86134de077` (`Use aligned malloc mappings for GC on Plan9`). Its `js/src/shell/js.cpp` has the updated patch 0010 applied and remains modified in that checkout.
- **Host / target:** Linux Mint x86_64 host; target `x86_64-unknown-plan9` cc9 runtime, stock 9front `11952` amd64 under QEMU (1000M RAM, 2 vCPUs).
- **Test transport:** unmodified upstream Python harnesses invoked `js/harness/js-remote.py`, which forwarded argv/stdout/stderr/exit status over TCP to `js/harness/plan9-agent.c` running in the guest. Guest test tree mirrored at `/tmp/js-src`; guest shell `/tmp/js`.

### Patch 0010 fix and worker/shutdown verification

`CONFIRMED` root cause of the previous `evalInWorker` rc132:

- Old patch 0010 called `exit(result)` before `main`'s automatic objects were destroyed. The static `workerThreads` destructor then destroyed a still-joinable `Thread`, hitting the release assertion in `Thread::~Thread` (crash PCs observed at `0x679ad3`; `Thread::join` clears `hasThread` at `0x679d0d`).
- Updated `patches/0010-plan9-shell-exit-status.patch` wraps `main`'s body in an `XP_PLAN9` scope and calls `exit(result)` only after local destructors (including `KillWatchdog` and `KillWorkerThreads`) run. Numeric exit codes are still preserved by calling `exit()` instead of returning a nonzero `int` from `main`.
- `BUILT`: build 15 (`js/logs/build-15.log`) rebuilt the shell successfully with the updated patch; deployed to `/tmp/js` in the guest. Artifact `js/obj-plan9/dist/bin/js` SHA-256 `3ba0e8a03d9159d6c6ce231fb6038d1d22e6175b4d199e0cd2f22874a49492`.
- `TESTED` in the guest: worker/shutdown probes `worker-print-sleep`, `worker-sleep-worker`, `no-threads-worker`, `helper-thread-count`, `worker-twice`, `worker-and-gc`, and baseline all exited rc0. Exit-code probes still work: uncaught `throw new Error('x')` exits rc3 with stderr; `quit(59)` exits rc59.

### Fresh native JS test subsets

`TESTED`: fresh VM launched, agent started (`AGENT_READY pid=448 port=20701`), tests re-extracted to `/tmp/js-src`, and both fixed subsets run serially (`-j 1`, timeout 70s, `--jitflags=none --no-xdr`) through the remote wrapper. No test files or harness rules were edited or skipped by us.

- **jit-test subset** (125 listed tests): harness output `Results: PASS: 122, FAIL: 3, TIMEOUT: 0, SKIP: 6 | 108.1s`; log `js/logs/jit-test-subset.log`, failure list `js/logs/jit-test-failures.txt`, run record `js/logs/vm-suite-run-final.log`.
  - `OBSERVED`: upstream jit-test computes its PASS counter as `n - len(failures)` without subtracting `SKIP` (`js/src/tests/lib/jittests.py`), so the literal PASS count includes the 6 skipped entries; the 125-test outcome is 116 passed, 6 skipped, 3 failed.
- **jstests subset** (`non262/JSON Number Math Error Exceptions Array Date`): harness output `Results: PASS: 134, FAIL: 6, TIMEOUT: 0, SKIP: 1 | 111.5s` (141 tests collected because `Array` matches `ArrayBuffer`); log `js/logs/jstests-subset.log`, failure list `js/logs/jstests-failures.txt`.
- **Failure group 1 — kernel OOM kill (3 jit-test failures, all rc134, empty stderr):** `arrays/grow-large-array.js`, `strings/bug-2017678.js`, `strings/bug1972669.js`. Serial console recorded `js <pid>: Killed: Insufficient physical memory`; the kernel kill bypasses SpiderMonkey's JS OOM exception path. For `allow-oom` tests the unmodified jit-test predicate expects stderr to contain `out of memory`, which cannot match an empty-stderr kernel kill.
- **Failure group 2 — Date timezone (6 jstests failures, all rc3):** `non262/Date/realm-time-zone.js`, `non262/Date/time-zone-2038-pst.js`, `non262/Date/realm-locale.js`, `non262/Date/time-zone-path.js`, `non262/Date/time-zone-etc_localetime.js`, `non262/Date/time-zone-pst.js`. These assert default PST8PDT behavior. Earlier probes (`js/logs/vm-runtime-probes.log`) showed `/env/TZ=PST8PDT` changes `new Date(0).toString()` to PST/GMT-0800 but `getTimeZone()` stays `UTC`, because cc9 `localtime_r`/`localtime` return UTC and `tzset` is empty. Fixing this needs cc9 timezone support in the runtime, not a test change.

### Controlled allocation / OOM probes

`TESTED` and recorded in `js/logs/vm-oom-probes.log` (probes6 and probes7, including serial delta and source analysis):

- Max-string boundary: `'a'.repeat(1073741824)` and `'a'.repeat(1073741823)` both throw caught `RangeError` ("repeat count must be less than infinity and not overflow maximum string size").
- Large rope strings and buffers succeed: `repeat(256M)` / `repeat(512M)`, `ArrayBuffer(256M)` / `ArrayBuffer(384M)`, dense `Array(12M).fill(1)` (~29.18s) and `Array(16M).fill(1)` (~38.90s).
- `bug1972669`: `"A".repeat(715827882)` alone succeeds as a rope in 0.44s; `s.slice(0,-1)` alone is OOM-killed rc134 after ~5.28s; the test's `slice(0,-1)+"\\"` is OOM-killed rc134. Source analysis: `String_repeat` is self-hosted rope construction, and `SubstringKernel` flattens the rope substring, allocating ~716 MB before `JSON.stringify`.
- `bug-2017678`: building 2000 objects with a 2,000,000-char key succeeds (1.18s); `JSON.stringify` of 50 such objects succeeds with 100,000,351 chars (2.18s); 100 objects is OOM-killed rc134 (4.09s); full 2000-object probe is OOM-killed rc134 (5.59s). The kernel kills the shell during formatting before SpiderMonkey's maximum-string `InternalError` path.
- `grow-large-array`: the test grows a dense array to 32M elements by repeated 100k spread-push; the 12M/16M dense fills succeeded, while the full growth run is OOM-killed rc134. Guest serial delta for probes7 recorded three kill lines per rc134 probe (main process plus helper threads, 9 lines for 3 killed runs).

### GC memory backend audit (patch 0009)

`OBSERVED` from `js/src/gc/Memory.cpp`, `js/src/gc/BufferAllocator.cpp`, cc9 runtime headers, and disassembly of pinned `libcc9cxx.a` `posix_llvm.o`:

- `MapAlignedPages` on `XP_PLAN9` uses `posix_memalign(&region, alignment, length)`, `memset(region, 0, length)`, and `RecordMemoryAlloc(length)`. It ignores the `commit` parameter, so `Commit::No` requests (e.g. contiguous nursery reservation) still allocate and zero eagerly.
- `UnmapInternal` calls `free(region)`; `UnmapPages` asserts alignment/page length then frees and calls `RecordMemoryFree(length)`.
- `ProtectMemory` is a no-op on `XP_PLAN9`; `ProtectPages`/`UnprotectPages` enforce no page permissions/guard pages.
- `BufferAllocator::shrinkLarge` is disabled on `XP_PLAN9` (same treatment as Windows), because a malloc-backed aligned region cannot be partially unmapped.
- Decommit is currently a **successful no-op**: cc9 `sysconf(_SC_PAGESIZE)` returns `0x1000`/4096 (disassembly case 30), so `DecommitEnabled()` is true; `MarkPagesUnusedSoft`/`Hard` call `madvise(region, length, MADV_DONTNEED)`, and cc9's `madvise` (`posix_llvm.o` at `0xf00`) simply returns 0 without releasing pages.
- `AllocateMappedContent`/`DeallocateMappedContent` were not exercised. `AllocateMappedContent` calls `MapAlignedPages` then `mmap(..., MAP_FIXED, ...)` at that address; cc9's `mmap` shim ignores the requested address, mallocs a new buffer, and reads the file into it, while `DeallocateMappedContent` calls `munmap`. This path is not compatible with the current shim as-is and remains blocked/unverified.
- `MapAlignedPagesAsStack` calls `MapAlignedPages` on non-OpenBSD systems, so it inherits the aligned malloc behavior; no dedicated Plan 9 stack mapping was separately exercised.

### M2.0 `m2/pages.h` comparison and decision

`OBSERVED` from `m2/pages.h` and `m2/TEST_RESULTS.md`:

- M2.0 is **PASS** natively for its tested subset: 1 MiB-aligned 1 MiB chunk, 8 threads sharing `brk` growth with zeroed/no-overlap pages, `segfree` decommit releasing/re-zeroing a page, and oversized request returning null. It uses a global mutex/bitmap, `brk` (24) to grow the shared data segment from `end` rounded up to 1 MiB, and `segfree` (32) to release pages.
- API limits: `map(len, align)` requires nonzero `len` multiple of 4096 and power-of-two `align >= 4096`; `MAXPAGES = 1 << 18` caps the arena at 1 GiB of virtual addresses. `map` does not `memset`; it relies on kernel zeroed fresh/released pages.
- `decommit(p, len)` returns bool while leaving the used bitmap set. `unmap(p, len)` calls `decommit`, aborts via `die("segfree failed")` on syscall failure, then clears bitmap entries. Freed addresses stay in the `brk` arena and can be reused.
- Missing/unsuited for direct integration: no Protect/Unprotect (no mprotect), no file-backed mapped content, no soft-vs-hard decommit distinction, no random/high-address mapping, no separate stack-mapping support, a 1 GiB cap, and an abort-on-failure `unmap` policy.
- **Decision:** keep patch 0009's `posix_memalign`/`free` backend for the current JS shell. It already provides 1 MiB alignment, zeroing, thread-safe allocation/free via cc9, has no 1 GiB cap, and is exercised by build 15 plus the fresh test subsets. M2.0 remains a verified prototype; revisiting it is useful when implementing real decommit/address-space behavior (e.g. routing `MarkPagesUnusedHard` through `segfree` or replacing the malloc-backed GC arena), with tests for failure handling, address reuse, >1 GiB, and threads. This assessment is also appended to `m2/TEST_RESULTS.md`.

### Remaining limitations and blockers

- Full-tree build (`make -C js/obj-plan9 -j4`) remains deferred: undeclared `open_memstream` in `js/src/jsapi-tests/testPrintError.cpp`, undeclared `caddr_t` in `mfbt/tests/TestPoisonArea.cpp`, and prior shared-library link failure `undefined symbol: main`.
- JIT and Wasm executable-memory paths remain unvalidated because JIT is disabled (`--disable-jit` / `JS_CODEGEN_NONE=1`).
- GC `ProtectPages`/guard-page enforcement absent; GC decommit (`madvise`) is a successful no-op; `BufferAllocator::shrinkLarge` disabled; `AllocateMappedContent`/`DeallocateMappedContent` unverified/incompatible with cc9's malloc-backed mmap shim; `Commit::No` ignored by the aligned malloc backend.
- Six Date jstests fail due to cc9 timezone behavior (`localtime_r`/`localtime`/`tzset`); six jit-test skips are harness outcomes, not run failures.
- Three jit-test OOM tests fail because the 1000M-RAM guest kernel kills large-allocation attempts (rc134, empty stderr) before JS-level OOM error reporting; full suites (9711 jit-test, 60511 jstests) were not run in this QEMU session. Only the documented fixed subsets were run.
- Gecko embedding, XPCOM startup, NSPR/Necko, NSS/TLS, widget/graphics, and multiprocess Firefox paths were not worked on or validated.

### Git state (end of session)

- Gecko9 `master` changes committed without pushing: updated `patches/0010-plan9-shell-exit-status.patch`, new `js/harness/js-remote.py` and `js/harness/plan9-agent.c`, all session logs under `js/logs/` including `vm-oom-probes.log`, this ledger entry, README count update, and the M2.0 assessment in `m2/TEST_RESULTS.md`.
- Firefox checkout `/home/jxstkxrsty/firefox-878c1c96` kept at downstream HEAD `984f47e5d2` with its existing modified `js/src/shell/js.cpp` preserved (patch 0010 update not committed in that checkout).

## Session 2027-01-01 — JS OOM allocation ceiling and rope-substring fallback

### Session identification

- **Date:** 2027-01-01 (UTC/CET).
- **Agent / model:** OpenCode / DeepSeek V4.1 Flash 1214 Free.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`; starting HEAD `14479b7` (`Implement Plan9 POSIX timezone support and fix Date tests`).
- **Firefox checkout:** `/home/jxstkxrsty/firefox-878c1c96`, base revision `878c1c96...` (Firefox `164.0a1`), downstream HEAD `984f47e5d2`. Existing modified `js/src/shell/js.cpp` and `js/src/vm/DateTime.cpp` were preserved; `js/src/builtin/String.cpp` was modified for patch 0012.
- **Host / target:** Linux Mint x86_64 host; cc9 cross runtime built from tracked `rust/cc9/runtime/`; tested shell deployed to stock 9front `11952` amd64 under QEMU (`1000M` RAM, `2` vCPUs).

### Starting state

- `CONFIRMED` previous timezone fix (commit `14479b7`, patch `0011`) made all Date tests pass; baseline jstests subset was 140 pass, 0 fail, 1 skip (`js/logs/jstests-tz.log`).
- `OBSERVED` baseline jit-test subset still failed the three OOM tests (`arrays/grow-large-array.js`, `strings/bug-2017678.js`, `strings/bug1972669.js`) with rc134 kernel kills (`Killed: Insufficient physical memory`) and empty stderr (`js/logs/jit-test-subset.log`).
- `OBSERVED` `strings/bug1972669.js` slices a ~716 MB rope; `SubstringKernel` flattened it into a contiguous dependent string before the test's later `JSON.stringify` OOM check, causing a kernel kill instead of catchable JS OOM.

### New implementation

- `rust/cc9/runtime/n9libc.c`: added a process-wide active-allocation ceiling so allocation failure returns NULL/ENOMEM and SpiderMonkey's normal JS OOM exception path runs instead of the 9front kernel killing the shell.
  - `CONFIRMED` ceiling is read once lazily on first allocation via raw `n9_open`/`n9_pread`/`n9_close` from `/env/GECKO9_MAX_MEM`, accepting bytes with optional `K`/`M`/`G` suffix; `0` disables the limit; unset/invalid falls back to `384 MiB` (`CC9_DEFAULT_MAX_MEM`).
  - `CONFIRMED` atomic `cc9_active_bytes` tracks allocated allocator block bytes (header + alignment padding included). `cc9_charge` uses a CAS loop to reject allocations that would exceed the ceiling; `cc9_uncharge` subtracts on `free`.
  - `CONFIRMED` split `malloc_core`/`free_core` from public `malloc`/`free`; added `cc9_predict_block_bytes` matching all cc9 allocator size classes and `cc9_ptr_block_bytes` recovering aligned-allocation bases so `aligned_alloc`/`posix_memalign` blocks charge and uncharge accurately.
  - `CONFIRMED` `realloc` now charges only the size-class delta, handles aligned blocks through the same path, early-returns when existing usable capacity fits, and on failure leaves the old block intact and correctly accounted.
  - `CONFIRMED` cc9's pinned `mmap`/`munmap` shim is malloc/free-backed, so mapped pages are accounted by the same ceiling; `SOURCE.sha256` updated to `d078989a8cedaa915acdd987bb4061aadb89a11ec17307fec8833363371f06c6  runtime/n9libc.c`.
- `patches/0012-plan9-rope-substring-oom-fallback.patch`: modified `js/src/builtin/String.cpp`.
  - Adds `SubstringRopeFallback` and `NewSubstringString`. The normal path still tries `NewDependentString` (flattening rope bases) first, preserving standard behavior when allocation succeeds.
  - On `isThrowingOutOfMemory()`, calls `cx->recoverFromOutOfMemory()` and builds the substring as a rope over matching subranges rather than flattening, so operations that do not require contiguous chars (such as `slice(0,-1)` in `bug1972669.js`) succeed cheaply and later allocations report catchable JS OOM.
  - `git diff --check` passed; `git apply --check --reverse` matched the Firefox worktree.

### Build results

- `BUILT` via `rust/cc9/build-runtime.sh` (logs `js/logs/build-runtime-oom.log`, `js/logs/build-runtime-oom2.log`): source manifest ok, base archive hashes ok; final `libcc9cxx.a` SHA-256 `d58122eae1439629caa11d259562b4276e723d048badf9abf02920808b011268`, `libcc9m.a` SHA-256 `cd8ece37220ee5da85ad57e8f007a10c28008da34980527215aa1a4e67517431`.
- `BUILT` changed `String.cpp` object in full-tree attempt (log `js/logs/build-19.log`); the build still failed later on the known unrelated `jsapi-tests/testPrintError.cpp:19` undeclared `open_memstream`, so full-tree build remains blocked. Repacked `libjs_static.a` (`js/logs/build-20.log`).
- `BUILT` shell relinked and deployed (`js/logs/build-21.log`, final relink `js/logs/build-22.log`): artifact `js/obj-plan9/dist/bin/js`, 44,167,819 bytes, SHA-256 `5b7b59f515b74b82d2e25dc99167adf7b201b25472dc4c20fc4ca77a4f44d010`.
- Host/guest transport was recreated in `/tmp/opencode` (stock 9front QEMU VM, `/tmp/opencode/www` HTTP server, `js/harness/plan9-agent.c` agent on guest port 20701, tests extracted at `/tmp/js-src`).

### Test results (native 9front guest)

- `TESTED` **jit-test subset** (125 listed tests, `--jitflags=none --no-xdr`, no test edits/skips from us): `Results: PASS: 125, FAIL: 0, TIMEOUT: 0, SKIP: 6 | 102.1s` and `PASSED ALL` (`js/logs/jit-test-subset-after-oom.log`). Zero failures; 6 harness skips. Because upstream jit-test's PASS counter includes skips, this is 119 runnable tests passed + 6 skipped.
- `TESTED` **jstests subset** (`non262/JSON Number Math Error Exceptions Array Date`, 141 collected): `Results: PASS: 140, FAIL: 0, TIMEOUT: 0, SKIP: 1 | 118.0s` and `PASS` (`js/logs/jstests-subset-after-oom.log`); failure file `js/logs/jstests-failures-after-oom.txt` empty. Zero failures, 1 skip.
- `TESTED` guest serial kernel-OOM check during both suite runs: `0` occurrences of `Killed: Insufficient physical memory`.
- `TESTED` OOM/accounting probes saved in `js/logs/oom-ceiling-probes.log`:
  - `strings/bug1972669.js`: rc0 in 0.49s with empty stderr.
  - `strings/bug-2017678.js`: rc3 in 1.88s with `uncaught exception: out of memory`.
  - `arrays/grow-large-array.js`: rc3 in 2.95s with `uncaught exception: out of memory`.
  - `GECKO9_MAX_MEM` override: default, `64M`, `128M`, `256M`, and invalid `bogus` (fallback to default) all reject a 300 MiB `ArrayBuffer` with caught `out of memory`; `0` (unlimited) allocates 300 MiB successfully; under `128M` five repeated 64 MiB `ArrayBuffer` alloc/free/gc iterations all succeed, confirming freed bytes are uncharged.
  - Native C probe `memprobe3` linked with cc9: under default and `128M`, four `mmap`/`munmap` 32 MiB cycles succeed, failed 8 MiB->300 MiB `realloc` leaves old block intact, subsequent 64 MiB allocation succeeds, and 32 MiB `posix_memalign` succeeds; under `GECKO9_MAX_MEM=0`, the 300 MiB realloc succeeds. No kernel OOM kills in the serial log.

### Remaining limitations and blockers

- The ceiling tracks active allocator block bytes, not resident/virtual memory: cc9 retains freed blocks in per-thread/global/big-class caches and growth in the `brk` arena, so process RSS can exceed `GECKO9_MAX_MEM`. It is a configurable allocation guard, not a hard 9front resource limit; setting it too high or `0` can still let the kernel OOM-kill the process.
- `/env/GECKO9_MAX_MEM` is read once per process on the first allocation; changing it affects newly started processes only. Invalid/overflowing values fall back to the 384 MiB default.
- Full-tree build remains blocked by unrelated `jsapi-tests/testPrintError.cpp:19` undeclared `open_memstream` (plus previously noted `TestPoisonArea.cpp` `caddr_t` and shared-library `undefined symbol: main`).
- JIT/Wasm executable memory remains unvalidated (`--disable-jit`); GC `ProtectPages` is a no-op, `madvise` decommit is a successful no-op, `BufferAllocator::shrinkLarge` disabled, and file-backed `AllocateMappedContent`/`DeallocateMappedContent` unverified/incompatible with the malloc-backed mmap shim.
- Only the fixed JS shell and documented subsets were tested; full suites, Gecko embedding, XPCOM, NSPR/Necko, NSS/TLS, widget/graphics, and multiprocess Firefox were not built or validated.

### Git state (end of session)

- Gecko9 `master` changes committed without pushing: `rust/cc9/runtime/n9libc.c`, `rust/cc9/SOURCE.sha256`, `patches/0012-plan9-rope-substring-oom-fallback.patch`, session build/test/probe logs under `js/logs/`, this ledger entry, and the README status update.
- Pre-existing untracked file `exit` preserved untouched. Firefox checkout `/home/jxstkxrsty/firefox-878c1c96` remains at downstream HEAD `984f47e5d2` with its existing modified files including `js/src/shell/js.cpp`, `js/src/vm/DateTime.cpp`, and `js/src/builtin/String.cpp` preserved (not committed in that checkout).

## Session 2027-01-02 — Runtime hardening and reproducible native allocator/JS tests

### Session identification

- **Date:** 2027-01-02 (UTC/CET).
- **Agent / model:** OpenCode / DeepSeek V4.1 Flash 1214 Free.
- **Working directory:** `/home/jxstkxrsty/gecko9`; branch `master`; starting HEAD `52038d0` (`Improve native runtime memory management`).
- **Firefox checkout:** `/home/jxstkxrsty/firefox-878c1c96`, base revision `878c1c96...` (Firefox `164.0a1`), downstream HEAD `984f47e5d2`; modified `js/src/shell/js.cpp`, `js/src/vm/DateTime.cpp`, and `js/src/builtin/String.cpp` preserved.
- **Host / target:** Linux Mint x86_64 host; cc9 cross runtime built from tracked `rust/cc9/runtime/`; tested native artifacts on stock 9front `11952` amd64 under QEMU (`1000M` RAM, `2` vCPUs, serial socket `/tmp/opencode/rust9-vm/serial.sock`).

### Starting state and runtime hardening (`52038d0`)

- `OBSERVED` previous session left the OOM allocation ceiling and rope fallback at `fea3cf5`; commit `52038d0` tightened the same runtime before the tests below:
  - `rust/cc9/runtime/n9libc.c`: global allocator accounting/ceiling hardening, `cc9_mem_active_bytes()`/`cc9_mem_limit_bytes()` diagnostics in `rust/cc9/runtime/include/cc9mem.h`, trimmed/non-overflowing `/env/GECKO9_MAX_MEM` parsing, `ENOMEM`/`EINVAL` error reporting, `aligned_alloc`/`posix_memalign` validation and errno preservation, `calloc`/`realloc` overflow and accounting checks, `mmap(SIZE_MAX)` wrapper rejecting the pinned malloc-backed shim's wraparound, `BIG_MAXK=48` bound for `g_big`, charged per-thread `mcache` metadata, and exact-class small-block fallback when `mcache` allocation fails.
  - `rust/cc9/runtime/pthread.c`: thread slot availability checked before `rfork` with `EAGAIN` on exhaustion, trampoline registers its slot before allocation-capable work, and `thread_teardown()` frees `etls`/`tsd` and releases `mcache` while the slot is still live before marking the thread dead.
  - `rust/cc9/build-runtime.sh` + `rust/cc9/SOURCE.sha256`: rename pinned `mmap` to `cc9_base_mmap` before supplying the public wrapper; manifest updated.
- `BUILT` runtime rebuild (`js/logs/build-runtime-hardening.log`): source manifest ok, base archive hashes ok; `libcc9cxx.a` SHA-256 `64b3fcbabb3e250ef5c3bdb0a463061ae123f5d3533e3372ccfb88fac8e07dd6`; `libcc9m.a` unchanged `cd8ece37220ee5da85ad57e8f007a10c28008da34980527215aa1a4e67517431`.
- `BUILT` shell relink against the hardened runtime (`js/logs/build-shell-hardening.log`): `js/obj-plan9/dist/bin/js`, 44,168,173 bytes, SHA-256 `1304584d58de746c5de9eb11ba2893a9d0f886aec67bff15cfe29feb606b3d74`, copied to guest `/tmp/js`.

### New reproducible native test sources and runners

- `tools/p9guest.py`: host serial-console client, one-shot HTTP file server for guest `hget` over QEMU user networking (`10.0.2.2`), and external `vm.py` fresh-VM wrapper.
- `rust/cc9/tests/test_allocator.c`: native cc9 allocator test covering exact size-class accounting, `calloc`/multiply overflow, aligned allocation and invalid alignments, `posix_memalign` error contracts, `realloc` same-capacity/grow/shrink-accounting/failure-preserves-old-block, `mmap`/`munmap` and `SIZE_MAX` boundaries, TSD/thread teardown and cache reuse, concurrent stress, and ceiling OOM paths.
- `rust/cc9/tests/test_mem_limit.c`: fresh-process modes `limit <expected-bytes>`, `ceiling` (exact `4M` boundary), and `thread_fail` (`1M` pthread stack OOM returning `EAGAIN` without charge leak).
- `rust/cc9/tests/run-native.py`: cross-compiles the two C tests with `js/cc9-clang -O2 -fno-builtin -Wall -Wextra -Wno-non-power-of-two-alignment -Wno-alloc-size`, uploads them to the guest, runs 11 fresh shell processes with `/env/GECKO9_MAX_MEM` set/removed per case, and restores `/env/GECKO9_MAX_MEM` cleanup.
- `js/tests/oom_gc_recovery.js`: under `GECKO9_MAX_MEM=64M`, holds a 32 MiB `ArrayBuffer`, requests three more 32 MiB buffers per iteration (48 catchable OOMs total), checks the live buffer, drops all references including the typed-array view, runs `gc()`, verifies a recovered 32 MiB buffer and post-recovery JS string, over 16 iterations.
- `js/tests/rope_substring_fallback.js`: under `GECKO9_MAX_MEM=32M`, builds a 64 MiB rope and runs 24 iterations of rope substrings, nested rope substrings, head/tail checks, and periodic `gc()`, then verifies the ordinary flattening path still returns a linear substring when memory is available.
- `js/tests/run-native.py`: uploads the built shell and both scripts, runs each in a fresh guest JS shell process with its `GECKO9_MAX_MEM` value, and cleans up the env file.

### Build and test evidence (native 9front under QEMU)

- `TESTED` native C test matrix (`python3 rust/cc9/tests/run-native.py`, log `js/logs/native-cc9-tests.log`; binary hashes `test_allocator` `a6606e8a8af63f87e249be9e779df1c7d2448a8685115bfd07085a62ef8d7614`, `test_mem_limit` `1bebb8ef2ee416bcdb0d8ca703e8c0382a2dd3525d75ff6d5b17ae6d4e3c5f6e`):
  - `NATIVE_CC9_TEST_SUMMARY cases=11 passed=11 failed=0`, `NATIVE_CC9_TEST_PASS`.
  - Default `test_allocator` (`-O2 -fno-builtin`): `ALLOCATOR_TEST checks=333 failures=0 active=12240`, `ALLOCATOR_TEST_PASS`.
  - Environment parsing cases: unset -> `402653184`; `0` -> `18446744073709551615`; `64K` -> `65536`; `1M` -> `1048576`; `4G` -> `4294967296`; `' 2M '` -> `2097152`; `bogus` -> `402653184`; overflow `999999999999999999999M` -> `402653184`.
  - `ceiling` mode under `4M`: `MEM_LIMIT_TEST checks=17 failures=0 active=12288`, `MEM_LIMIT_TEST_PASS` (nonzero runtime/stdio baseline accepted as `<64 KiB`, exact deltas checked).
  - `thread_fail` mode under `1M`: `MEM_LIMIT_TEST checks=5 failures=0 active=12288`, `MEM_LIMIT_TEST_PASS`.
- `TESTED` native constrained-memory JS tests (`python3 js/tests/run-native.py`, log `js/logs/native-js-tests.log`; shell hash above; `oom_gc_recovery.js` SHA-256 `2396cce01b064a026748bcfdd5c65dbe0a9f87e8c2a41929a547ca17b1d89ff9`, `rope_substring_fallback.js` SHA-256 `cb1ab21138bedbaa4a852db1166b6bdf905d780864693711f4a086d40c04cbab`):
  - `oom_gc_recovery` under `64M`: `OOM_GC_RECOVERY_PASS iterations=16 caught=48`.
  - `rope_substring_fallback` under `32M`: `ROPE_SUBSTRING_FALLBACK_PASS iterations=24 fallbacks=24 nested=24`.
  - `NATIVE_JS_TEST_SUMMARY cases=2 passed=2 failed=0`, `NATIVE_JS_TEST_PASS`.
- `TESTED` upstream jit-test subset after hardening (`--jitflags=none --no-xdr --format automation`, log `js/logs/jit-test-subset-after-hardening.log`): `Results: PASS: 125, FAIL: 0, TIMEOUT: 0, SKIP: 6 | 113.4s`, `PASSED ALL`, `JIT_RC=0`. Upstream's PASS counter includes skips, so 119 runnable tests passed and 6 were skipped by unmodified upstream directives.
- `TESTED` upstream jstests subset after hardening (`non262/JSON non262/Number non262/Math non262/Error non262/Exceptions non262/Array non262/Date`, `--format automation`, log `js/logs/jstests-subset-after-hardening.log`): `Results: PASS: 140, FAIL: 0, TIMEOUT: 0, SKIP: 1 | 173.2s`, `JSTESTS_RC=0`.
- `OBSERVED` guest serial kernel-OOM check after all runs: `0` occurrences of `Killed: Insufficient physical memory`.
- `OBSERVED` test-only issues found and fixed without weakening checks:
  - `test_mem_limit.c` originally required initial active bytes `0`; runtime/stdio baseline is about `12 KiB`, so it now requires a small nonzero baseline and validates exact relative deltas.
  - clang `-O2` without `-fno-builtin` eliminated dead alloc/free calls and folded overflow calls without setting `errno`; runner now always compiles with `-fno-builtin`.
  - `oom_gc_recovery.js` initially kept a `Uint8Array` view alive across `gc()`, pinning the 32 MiB buffer; the test now drops both view and buffer references before GC.

### Exact skipped upstream tests and conditions (no local edits/exclusions)

- `TESTED` jit-test automation output identified six `code 59` skip exits:
  - `jit-test/tests/basic/basic-fuses.js` — `skip-if: !(getBuildConfiguration('debug')||getBuildConfiguration('fuzzing-defined'))`; observed both false on this release build.
  - `jit-test/tests/gc/gczeal.js` — `skip-if: !hasFunction["gczeal"]`; release shell lacks `JS_GC_ZEAL` functions (`hasFunction.gczeal` false after prologue stubs).
  - `jit-test/tests/gc/incremental-state.js` — `skip-if: !hasFunction["gczeal"]`; same reason.
  - `jit-test/tests/gc/incremental-abort.js` — `skip-if: !getBuildConfiguration("has-gczeal") || (getBuildConfiguration("osx") && getBuildConfiguration("arm64"))`; observed `has-gczeal` false.
  - `jit-test/tests/arrays/densify-sparse-oom.js` — `skip-if: !hasFunction.oomAtAllocation`; release shell lacks `DEBUG`/`JS_OOM_BREAKPOINT` allocation-failure test functions.
  - `jit-test/tests/arrays/set-length-oom.js` — `skip-if: !hasFunction.oomAtAllocation`; same reason.
- `TESTED` jstests automation output identified one `TEST-KNOWN-FAIL ... | (SKIP)`:
  - `non262/Array/regress-157652.js` — `// |reftest| skip-if(is64Bit||Android) -- No test results`; build ABI is `x86_64-gcc3` (`is64Bit` true), target OS `Plan9` (`Android` false).
- `CONFIRMED` no upstream test source or directive was modified; all skip conditions were evaluated by the unmodified Mozilla harnesses and shell.

### Remaining limitations and blockers

- Recorded native test runs used the already-running QEMU stock 9front serial VM; the runners' optional `--fresh-vm` path through external `vm.py` was added for reproducibility but was not exercised in these recorded results.
- The allocation ceiling remains an active-allocator-block accounting guard, not process RSS or a kernel resource limit; caches/`brk` growth can exceed the configured number. `/env/GECKO9_MAX_MEM` is read once per process, so tests use separate processes per value.
- Skip reasons above reflect this release, non-debug, `--disable-jit` shell configuration; those six jit-test and one jstests files were not run. Full upstream suites remain unrun.
- Full-tree build still fails on unrelated `jsapi-tests/testPrintError.cpp:19` undeclared `open_memstream` (plus prior `TestPoisonArea.cpp` `caddr_t` and shared-library `undefined symbol: main`).
- JIT/Wasm executable memory remains unvalidated (`--disable-jit`); GC `ProtectPages` is a no-op, `madvise` decommit is a successful no-op, `BufferAllocator::shrinkLarge` is disabled, and file-backed `AllocateMappedContent`/`DeallocateMappedContent` remains unverified/incompatible with the malloc-backed mmap shim.
- Gecko embedding, XPCOM startup, NSPR/Necko, NSS/TLS, widget/graphics, and multiprocess Firefox paths remain unbuilt/unvalidated.

### Git state (end of session)

- Gecko9 `master` changes committed without pushing: `tools/p9guest.py`, `rust/cc9/tests/` (`test_allocator.c`, `test_mem_limit.c`, `run-native.py`), `js/tests/` (`oom_gc_recovery.js`, `rope_substring_fallback.js`, `run-native.py`), build/test logs under `js/logs/` (`build-runtime-hardening.log`, `build-shell-hardening.log`, `native-cc9-tests.log`, `native-js-tests.log`, `jit-test-subset-after-hardening.log`, `jstests-subset-after-hardening.log`), this ledger entry, and README updates.
- Pre-existing untracked file `exit` preserved untouched. Firefox checkout `/home/jxstkxrsty/firefox-878c1c96` remains at downstream HEAD `984f47e5d2` with its existing modified files preserved (not committed in that checkout).
