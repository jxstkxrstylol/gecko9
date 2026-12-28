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
