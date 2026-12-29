# Pinned cc9 runtime source and rebuild

This directory tracks the cc9 runtime C source snapshot and a script that
rebuilds the runtime objects for the Plan 9 target.

## Contents

- `runtime/` — pinned reference source for the cc9 C runtime (`fs.c`, `net9.c`,
  `netcompat.c`, `n9libc.c`, `poll.c`, `printf.c`, `pthread.c`, `shm9.c`,
  `stdio.c`) and its headers (`runtime/include/`).
- `runtime/signal_compat.c` — small tracked shim for the pinned base archive:
  the tracked `n9libc.c` signal() calls `cc9_signal_install()`, but the base
  archive's `posix_llvm.o` is older and does not export it. The shim routes
  the install through the base `sigaction()`, which already calls
  `cc9_set_sigh()` to keep the shared handler table in sync.
- `SOURCE.sha256` — SHA-256 manifest of every file under `runtime/`.
- `BASE.sha256` — SHA-256 pins for the cc9 base archives
  (`lib/libcc9cxx.a`, `lib/libcc9m.a`).
- `build-runtime.sh` — verifies both manifests, compiles the nine runtime C
  files (plus `signal_compat.c`) with clang for `x86_64-unknown-none-elf`
  (`-femulated-tls` and unwind tables), and replaces those objects in a copy
  of the base archive. It also exports the pinned base `posix_llvm.o`'s
  file-local reaper helper as global `cc9_register_child` (same function,
  identical `.text` bytes) for Rust std's raw-rfork spawn path.

## What is and is not rebuilt

The tracked snapshot contains only the cc9 C runtime .c files and headers. The
base archives also contain objects whose source is not in this snapshot:
libc++/libc++abi/libunwind (`lcx_*`, `abi_*`, `uw_*`), `crt0`, `n9syscall`,
`posix_llvm`, `setjmp`, and other support objects. Those remain pinned by the
exact SHA-256 hash of the base `libcc9cxx.a` in `BASE.sha256`.

The script therefore produces a new cc9 tree where all nine runtime C objects
plus `signal_compat.o` are built from source and the remaining objects come
from the hash-verified base archive. `libcc9m.a` is copied from the
hash-verified base archive.

The base `posix_llvm.o` is copied from the hash-verified archive with one
symbol-table change: its local `cc9_reap_forked` function is renamed and
globalized to `cc9_register_child` via `objcopy`, and its `.text` bytes are
checked to be unchanged. The function is the existing reaper registration
called by `fork()` after `n9_rfork`; Rust std's Plan 9 `Command::spawn` uses a
raw `n9_rfork` and calls `cc9_register_child(pid)` so `waitpid()` can reap the
child (see `library/std/src/sys/process/plan9.rs` in the rust9 std overlay).
Note that `cc9_reap_forked` does not use its argument, and the child of that
raw rfork path immediately execs, so no child-side reaper reset is needed.

## Build

```sh
CC9_BASE=$HOME/rust-plan9-cross/cc9 ./rust/cc9/build-runtime.sh
```

Output defaults to `rust/cc9/build/cc9` (override with `CC9_OUT`). The output
tree has `lib/libcc9cxx.a`, `lib/libcc9m.a`, and copies of `host/` and `test/`
when present. Use it as `CC9` for `rust/tests/*/build.sh`.

The compiler defaults to `clang` (override with `CC9_CLANG`). The generated
objects are not committed.

## Listener readiness

The tracked `runtime/net9.c` and `runtime/poll.c` include the listener-readiness
bridge used by mio: `poll()` special-cases an announced TCP listener and asks
`cc9_net_listener_poll()` to start one helper thread per listener. That helper
blocks in `/net/tcp/N/listen`, opens the accepted connection's data fd, and
queues it as one pending connection. `poll()` reports `POLLIN` while the queue
is non-empty; `accept()` consumes the queue slot (respecting `O_NONBLOCK`) and
wakes the helper to fetch the next connection. Closing the listener sends
`hangup` to the ctl to unblock the helper and closes any prefetched fds.
