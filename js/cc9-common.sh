# Shared configuration for the cc9 Plan 9 C/C++ compiler wrappers.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
: "${LLVM22:=$HOME/llvm22-root}"
CLANG_ROOT="$LLVM22"
CLANG_BIN="$CLANG_ROOT/usr/lib/llvm-22/bin"
CLANG_RES="$CLANG_ROOT/usr/lib/llvm-22/lib/clang/22"
LIBCXX_INC="$CLANG_ROOT/usr/lib/llvm-22/include/c++/v1"
CC9INC="${CC9_RUNTIME_INC:-$HERE/../rust/cc9/runtime/include}"
LDScript="$HERE/../rust/scripts/plan9.ld"
ELF2AOUT="$HERE/../rust/scripts/elf2aout.py"
: "${CC9:=${CC9_TREE:-$HERE/../rust/cc9/build/cc9}}"
if [ ! -f "$CC9/lib/libcc9cxx.a" ]; then
  for cand in "$HOME/rust-plan9-cross/cc9" "$CC9"; do
    if [ -f "$cand/lib/libcc9cxx.a" ]; then CC9="$cand"; break; fi
  done
fi
export LD_LIBRARY_PATH="$CLANG_ROOT/usr/lib/llvm-22/lib:$CLANG_ROOT/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
