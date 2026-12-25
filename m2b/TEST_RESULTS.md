# M2.1: freestanding startup, memory/string primitives, and file I/O (m2b)

Status: **PASS on stock 9front release 11952 amd64 (2 vCPUs)**. SpiderMonkey is
not integrated yet.

This is the smallest standalone prerequisite for the JavaScript shell: native
9front `argc`/`argv` entry, the string/memory routines needed by C/C++ engine
code, and raw 9front file syscalls. It was built independently of the M1
runtime, whose sources were afterward recovered in `m1src/` and integrated in
`m2c/`.

## Host build (in `m2b/`)

```
make clean && make
```

Build output:

```
text 3584 data 4 bss 4 entry 0x200030
```

Artifact SHA-1: `b566e16cccbaddfce42dc20ccdcdc4b56993aab4`.

## Native 9front transfer and run

The host served the artifact over HTTP on `10.0.2.2:18080`; on the guest:

```
hget -o /tmp/m2b http://10.0.2.2:18080/m2b
chmod +x /tmp/m2b
sha1sum /tmp/m2b
```

Guest SHA-1 matched the host artifact:

```
b566e16cccbaddfce42dc20ccdcdc4b56993aab4	/tmp/m2b
```

Native execution:

```
/tmp/m2b /tmp/m2b-test 7
```

Output:

```
ok   argc passed from 9front process stack
ok   argv[0] is the program path
ok   argv strings and terminating null
ok   strlen/strcmp/strncmp/strcpy
ok   memset/memcmp
ok   memmove overlap
ok   memcpy
ok   create file at argv[1]
ok   write binary payload
ok   open argv[1] for reading
ok   read returns identical payload
ok   seek to offset 8
ok   open missing file returns -1
ok   initialised data segment
M2.1 PASS
```

Exit status was success (empty rc `$status`). The created `/tmp/m2b-test` was
23 bytes containing `gecko9\0m2b\nfile payload`.

Failure-path check with missing arguments (`/tmp/m2b`) printed `FAIL` for the
three argument checks and exited with status `m2.1 failed: arguments` (reported
by rc as `m2b <pid>: m2.1 failed: arguments`), confirming the failure exit
status path.

## Implementation

- `start_args.s`: `_start` reads `[rsp]` as `argc` and `rsp+8` as `argv`, aligns
  the stack, and calls System V `cmain(int argc, char **argv)`. `sys4` saves the
  registers clobbered by 9front syscalls and passes the syscall number in `RBP`
  with four arguments on the stack.
- `libc.cc`/`libc.h`: `memcpy`, `memmove`, `memset`, `memcmp`, `strlen`,
  `strcmp`, `strncmp`, `strcpy`; `open`, `create`, `read`, `write`, `close`;
  `seek`; `say`; and `die`/`exits`.
- `m2b.cc`: native tests for the ABI bridge, helpers, file payload write/read,
  `seek`, missing-file error return, and `.data` presence.

## Bugs caught by the first native run and fixed

- 9front `SEEK` (39) uses the Plan 9 result-pointer ABI:
  `_seek(vlong *result, int fd, vlong offset, int whence)`. The initial direct
  `seek(fd, offset, whence)` call crashed with a bad syscall address. The wrapper
  now supplies an aligned stack result and returns its value.
- 9front `EXITS` (8) takes one status string (`nil` means success), not a numeric
  code. `die` now passes the message pointer or null.
- The initial `memmove`/`memcpy` test expected strings were miscalculated; the
  corrected expectations match overlapping-copy semantics.

## Limits / next

- This slice has no `malloc`/`brk` allocator, `errstr`, formatted output,
  environment access, process/thread primitives, or network I/O yet.
- The M1 runtime source was recovered in `m1src/`; `m2c/` integrates this
  slice's `libc.cc` with recovered M1 threads/TLS/crash handling and M2.0 page
  allocation, verified natively on stock 9front.
- SpiderMonkey/Rust sources and a Rust toolchain are not present in the supplied
  artifacts.
