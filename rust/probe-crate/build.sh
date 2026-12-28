#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
RUST_DIR="$(cd "$HERE/.." && pwd)"
: "${CC9:?set CC9 to the cc9 tree containing lib/libcc9cxx.a and lib/libcc9m.a}"
export RUSTUP_HOME="${RUSTUP_HOME:-$HOME/rust-9front-probe/rustup}"
export CARGO_HOME="${CARGO_HOME:-$HOME/rust-9front-probe/cargo}"
export PATH="$CARGO_HOME/bin:$RUST_DIR/scripts:$PATH"
export RUSTUP_TOOLCHAIN="${RUSTUP_TOOLCHAIN:-nightly-2026-07-01}"
export CC9
export CC9_LLD="${CC9_LLD:-ld.lld}"
export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-$RUST_DIR/target}"
cd "$HERE"
cargo build -p app --release \
  -Zbuild-std=std,panic_unwind \
  -Zjson-target-spec \
  --target "$RUST_DIR/targets/x86_64-unknown-plan9.json"
