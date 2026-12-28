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
    `os-ext` fd APIs. UDP loopback readiness and `send_to`/`recv_from` are
    now covered by the native `tests/mio-app` run (`udp_send_ok`,
    `udp_readable_event_ok`, `udp_recv_ok`). Listener readiness is covered by
    registering `TcpListener` with `READABLE`, checking no event before
    connect, then accepting after the readable event
    (`listener_idle_ok`, `listener_readable_event_ok`, `tcp_accept_ok`), using
    the tracked cc9 runtime's listener bridge.
  - Uses cc9 `accept4`, `pipe2`, and `fcntl` paths for nonblocking sockets
    and the pipe waker.
  - Adapts the pipe waker to `OwnedFd` plus `libc::read`/`libc::write`
    because the rust9 Plan 9 `std` overlay does not provide `File`'s
    `FromRawFd`/`AsFd` conversions.
  - Enables public `mio::unix::pipe` on Plan 9 with a `cfg(target_os =
    "plan9")` block in `src/sys/unix/pipe.rs`. `Sender`/`Receiver` own an
    `OwnedFd`, implement `Read`/`Write`/`AsRawFd`/`AsFd`/`FromRawFd`/
    `IntoRawFd`/`From<OwnedFd>`, and use cc9 `read(2)`/`write(2)` and
    `fcntl(F_GETFL/F_SETFL)` for `set_nonblocking`. `From<ChildStdin/Out/Err>`
    conversions are omitted on Plan 9 because the std overlay does not
    expose those raw-fd conversions.
  - Peer-close events (`is_read_closed`/`POLLHUP` after dropping the other
    end) are not reported on Plan 9 pipes: cc9's `pipe2` returns two
    bidirectional Plan 9 pipe fds and closing one end does not deliver EOF
    to the other. This is a cc9 runtime limitation, recorded in
    `GECKO9_PROGRESS.md`.
  - Disables the Unix-domain-socket module (Plan 9 `std` has no
    `std::os::unix::net`).
  - Sets `POLLRDBAND`/`POLLWRBAND` to `0` and gates out `POLLRDNORM`/`POLLWRNORM`
    debug formatting on Plan 9 because cc9 `poll.h` does not define them.
  - Removes the registry `.cargo-checksum.json`, which no longer matches the
    modified sources.
