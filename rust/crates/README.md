# Local patched crate copies

Minimal Plan 9 ports of crates vendored in the pinned Firefox checkout.
Original upstream license and notice files are preserved in each crate.

- `getrandom/` — getrandom 0.3.3.
  - Adds `src/backends/plan9.rs` using cc9's `libc::arc4random_buf`.
  - Selects the Plan 9 backend in `src/backends.rs`.
  - Adds the `target_os = "plan9"` `libc` dependency in `Cargo.toml` and
    `Cargo.toml.orig`.
  - Removes the registry `.cargo-checksum.json`, which no longer matches the
    modified sources.
- `mio/` — mio 1.2.4.
  - Reuses upstream `src/sys/unix/selector/poll.rs` as the Plan 9 selector
    and upstream `src/sys/unix/waker/pipe.rs` for the internal wake pipe.
  - Adds `target_os = "plan9"` to the `libc` target dependency and to the
    cfg gates selecting the poll backend, pipe waker, TCP/UDP modules, and
    `os-ext` fd APIs.
  - Uses cc9 `accept4`, `pipe2`, and `fcntl` paths for nonblocking sockets
    and the pipe waker.
  - Adapts the pipe waker to `OwnedFd` plus `libc::read`/`libc::write`
    because the rust9 Plan 9 `std` overlay does not provide `File`'s
    `FromRawFd`/`AsFd` conversions.
  - Keeps public `mio::unix::pipe` disabled on Plan 9 for that same `File`
    gap, and disables the Unix-domain-socket module (Plan 9 `std` has no
    `std::os::unix::net`).
  - Sets `POLLRDBAND`/`POLLWRBAND` to `0` and gates out `POLLRDNORM`/`POLLWRNORM`
    debug formatting on Plan 9 because cc9 `poll.h` does not define them.
  - Removes the registry `.cargo-checksum.json`, which no longer matches the
    modified sources.
