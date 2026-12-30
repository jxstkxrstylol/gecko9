# M2.0: GC page backend (pages.h)

Status: **PASS on stock 9front release 11952 amd64 (2 vCPUs)** using the supplied
`m2/m2a` binary (SHA-1 `49a4b7225a8abf08440d40af924abb332aae0c22`).
SpiderMonkey is not integrated yet.

## Native 9front run

Transferred `m2a` over HTTP and ran `/tmp/m2a` natively on stock 9front:

```
ok   1 MiB chunk, 1 MiB aligned
ok   8 threads: shared growth, zeroed, no overlap
ok   decommit releases and rezeroes
ok   too large returns null
M2.0 PASS
```

Exit status was success (empty rc `$status`). This exercises the real 9front
`brk` (24) and `segfree` (32) syscalls: shared growth across `rfork` threads,
fresh zeroed pages, `segfree` release and re-zeroing after decommit.

## Host emulation (earlier run)

Previously verified with the Linux host harness, `make test` (30 repeats also
passed before the final rebuild):

```
text 5208 data 4 bss 728580 entry 0x200030
ok   1 MiB chunk, 1 MiB aligned
ok   8 threads: shared growth, zeroed, no overlap
ok   decommit releases and rezeroes
ok   too large returns null
M2.0 PASS
```

The host harness emulates `brk`/`segfree`; the native run above supersedes the
earlier note that those syscalls were untested on 9front.

## Source-based rebuild status

The M1 runtime source was recovered from
`/home/jxstkxrsty/Downloads/gecko9-m1-sources.zip` and copied byte-for-byte to
`m1src/`. `m2/Makefile` now uses `../m1src/rt.h`, `../m1src/crt0.s`, and
`../m0/elf2aout.py`, and writes the rebuild to `m2a-rebuilt` so the supplied
`m2a` remains untouched.

From the repository root:

```
make -C m2 clean
make -C m2
```

Build output:

```
text 5208 data 4 bss 728580 entry 0x200030
```

`m2a-rebuilt` matched the supplied `m2/m2a` byte-for-byte
(SHA-1 `49a4b7225a8abf08440d40af924abb332aae0c22`, SHA-256
`a3acedcbeb1372ebef859b8e0c596287a0d1ebff09a6741c4fd9e153c59e864e`).
Native 9front `/tmp/m2a-rebuilt` printed the same four `ok` checks and
`M2.0 PASS` with success status. `m2c` builds on this recovered runtime and
records the integrated native verification in `m2c/TEST_RESULTS.md`.

Maps to js/src/gc/Memory.h (firefox 76881a5e): MapAlignedPages -> pages.map,
UnmapPages -> pages.unmap, MarkPagesUnusedHard -> pages.decommit.
Missing: Protect/Unprotect (no mprotect), mapped file content, stack mappings.

## Integration assessment vs current JS shell GC backend (2026-12-30)

`m2/pages.h` remains a standalone M2 prototype; it is not integrated into the
cc9-hosted SpiderMonkey shell. Verified properties and limits from source and
the native M2.0 run above:

- `map(len, align)` requires a non-zero `len` that is a multiple of 4096 and a
  power-of-two `align >= 4096`. Its base starts at `end` rounded up to 1 MiB;
  `MAXPAGES = 1 << 18` caps the bitmap at 1 GiB of virtual addresses. Growth
  uses raw 9front `brk` (24) under a global mutex shared across `rfork` threads.
- It relies on the kernel returning zeroed fresh pages rather than zeroing in
  `map`; the M2.0 test verified first-touch zeroes and reuse after release.
- `decommit(p, len)` calls `segfree` (32) and returns a boolean while leaving
  the used bitmap intact. `unmap(p, len)` calls `decommit`, aborts via
  `die("segfree failed")` on syscall failure, and only then clears bitmap
  entries. Freed address ranges stay inside the `brk` arena and can be reused.
- No page-protection API (`mprotect` equivalent), no file-backed mapping, no
  separate soft-decommit operation, no random/high-address mapping, and no
  dedicated stack-mapping flag. Current SpiderMonkey
  `MapAlignedPagesAsStack` simply calls `MapAlignedPages` except on OpenBSD, so
  no special stack flag is required there, but M2.0 only exercised ordinary
  aligned mappings.

The JS shell currently keeps patch 0009's `posix_memalign`/`free` backend in
`js/src/gc/Memory.cpp`; see the 2026-12-30 entry in `GECKO9_PROGRESS.md` for
the comparison and rationale.
