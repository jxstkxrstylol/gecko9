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
#   OBJCOPY     objcopy (default: objcopy)
#
# The base archive supplies the non-runtime objects (libc++/libc++abi/
# libunwind, crt0, n9syscall, posix_llvm, ...), because their sources are not
# in the cc9 runtime reference snapshot. The nine C runtime objects below are
# rebuilt from tracked source every run. posix_llvm.o is taken from the
# hash-pinned base archive and its file-local reaper helper is exported as
# cc9_register_child (code bytes unchanged) for Rust std's raw-rfork spawn.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/runtime"
OUT="${CC9_OUT:-$HERE/build/cc9}"
BASE="${CC9_BASE:?set CC9_BASE to the pinned base cc9 tree}"
CLANG="${CC9_CLANG:-clang}"
OBJCOPY="${OBJCOPY:-objcopy}"
RUNTIME_SOURCES=(fs net9 netcompat n9libc time9 poll printf pthread shm9 stdio signal_compat)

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
command -v "$OBJCOPY" >/dev/null || { echo "missing objcopy: $OBJCOPY" >&2; exit 2; }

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

echo "== export cc9_register_child and rename timezone stubs in pinned posix_llvm.o =="
# The base posix_llvm.o already implements child registration for fork() in
# its file-local cc9_reap_forked(pid). Rust std's Plan 9 spawn path performs a
# raw rfork and calls it as cc9_register_child(pid) to register the child with
# the same per-parent reaper. Export that existing routine under its external
# name without changing any instruction bytes. The base timezone symbols are
# UTC stubs; rename them out of the way so runtime/time9.c owns the POSIX
# names linked by hosted code.
ar p "$BASE/lib/libcc9cxx.a" posix_llvm.o > "$OUT/obj/posix_llvm.base.o"
"$OBJCOPY" \
  --redefine-sym cc9_reap_forked=cc9_register_child \
  --globalize-symbol=cc9_register_child \
  --redefine-sym mmap=cc9_base_mmap \
  --redefine-sym tzset=cc9_base_tzset \
  --redefine-sym localtime=cc9_base_localtime \
  --redefine-sym localtime_r=cc9_base_localtime_r \
  --redefine-sym mktime=cc9_base_mktime \
  --redefine-sym timegm=cc9_base_timegm \
  --redefine-sym tzname=cc9_base_tzname \
  --redefine-sym timezone=cc9_base_timezone \
  --redefine-sym daylight=cc9_base_daylight \
  "$OUT/obj/posix_llvm.base.o" "$OUT/obj/posix_llvm.o"
nm -g --defined-only "$OUT/obj/posix_llvm.o" | grep ' T cc9_register_child$' >/dev/null || {
  echo "posix_llvm.o does not export cc9_register_child" >&2
  exit 1
}
cmp <("$OBJCOPY" -O binary --only-section=.text "$OUT/obj/posix_llvm.base.o" /dev/stdout) \
    <("$OBJCOPY" -O binary --only-section=.text "$OUT/obj/posix_llvm.o" /dev/stdout) || {
  echo "posix_llvm.o .text changed during symbol export" >&2
  exit 1
}

echo "== replace runtime members in libcc9cxx.a =="
# GNU ar 'r' replaces an existing member in place, preserving archive member
# order (important for single-pass static link symbol resolution).
(
  cd "$OUT/lib"
  ar rcsD libcc9cxx.a \
    "$OUT/obj/fs.o" "$OUT/obj/net9.o" "$OUT/obj/netcompat.o" \
    "$OUT/obj/n9libc.o" "$OUT/obj/time9.o" "$OUT/obj/poll.o" "$OUT/obj/printf.o" \
    "$OUT/obj/pthread.o" "$OUT/obj/shm9.o" "$OUT/obj/stdio.o" \
    "$OUT/obj/signal_compat.o" "$OUT/obj/posix_llvm.o"
)

echo "== output =="
sha256sum "$OUT/lib/libcc9cxx.a" "$OUT/lib/libcc9m.a"
echo "$OUT"
