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
