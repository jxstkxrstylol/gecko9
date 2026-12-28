#!/bin/bash
# Build the cc9 C runtime objects from the pinned source in rust/cc9/runtime,
# replace them in a copy of the pinned base cc9 archives, and make a usable
# cc9 tree for rust9-ld.
#
# Config:
#   CC9_BASE    required; cc9 tree with pinned lib/libcc9cxx.a and lib/libcc9m.a
#               (SHA-256 hashes checked against rust/cc9/BASE.sha256)
#   CC9_OUT     output tree (default: rust/cc9/build/cc9)
#   CC9_CLANG   C compiler (default: clang)
#
# The base archive supplies the non-runtime objects (libc++/libc++abi/
# libunwind, crt0, n9syscall, posix_llvm, ...), because their sources are not
# in the cc9 runtime reference snapshot. The nine C runtime objects below are
# rebuilt from tracked source every run.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/runtime"
OUT="${CC9_OUT:-$HERE/build/cc9}"
BASE="${CC9_BASE:?set CC9_BASE to the pinned base cc9 tree}"
CLANG="${CC9_CLANG:-clang}"
RUNTIME_SOURCES=(fs net9 netcompat n9libc poll printf pthread shm9 stdio signal_compat)

echo "== verify pinned runtime source =="
(cd "$HERE" && sha256sum -c --quiet SOURCE.sha256)
echo "source manifest ok"

echo "== verify pinned base cc9 archives =="
(cd "$BASE" && sha256sum -c --quiet "$HERE/BASE.sha256")
echo "base archive hashes ok"

for f in "$BASE/lib/libcc9cxx.a" "$BASE/lib/libcc9m.a"; do
  [ -f "$f" ] || { echo "missing base archive: $f" >&2; exit 2; }
done
command -v "$CLANG" >/dev/null || { echo "missing compiler: $CLANG" >&2; exit 2; }

rm -rf "$OUT"
mkdir -p "$OUT/lib" "$OUT/obj"
cp "$BASE/lib/libcc9cxx.a" "$OUT/lib/libcc9cxx.a"
cp "$BASE/lib/libcc9m.a" "$OUT/lib/libcc9m.a"
if [ -d "$BASE/host" ]; then cp -a "$BASE/host" "$OUT/host"; fi
if [ -d "$BASE/test" ]; then cp -a "$BASE/test" "$OUT/test"; fi

CFLAGS=(
  -target x86_64-unknown-none-elf
  -ffreestanding
  -fno-stack-protector
  -fno-pic
  -fno-pie
  -O2
  -nostdlib
  -femulated-tls
  -fasynchronous-unwind-tables
  -I "$SRC/include"
)

echo "== compile cc9 runtime ($CLANG) =="
for name in "${RUNTIME_SOURCES[@]}"; do
  "$CLANG" "${CFLAGS[@]}" -c "$SRC/$name.c" -o "$OUT/obj/$name.o"
done

echo "== replace runtime members in libcc9cxx.a =="
# GNU ar 'r' replaces an existing member in place, preserving archive member
# order (important for single-pass static link symbol resolution).
(
  cd "$OUT/lib"
  ar rcsD libcc9cxx.a \
    "$OUT/obj/fs.o" "$OUT/obj/net9.o" "$OUT/obj/netcompat.o" \
    "$OUT/obj/n9libc.o" "$OUT/obj/poll.o" "$OUT/obj/printf.o" \
    "$OUT/obj/pthread.o" "$OUT/obj/shm9.o" "$OUT/obj/stdio.o" \
    "$OUT/obj/signal_compat.o"
)

echo "== output =="
sha256sum "$OUT/lib/libcc9cxx.a" "$OUT/lib/libcc9m.a"
echo "$OUT"
