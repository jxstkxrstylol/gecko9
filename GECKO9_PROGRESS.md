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
