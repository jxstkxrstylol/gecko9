# M2.2: recovered M1 runtime + M2.1 startup/libc + M2.0 page allocator (m2c)

Status: **PASS on stock 9front release 11952 amd64 (2 vCPUs)**. SpiderMonkey is
not integrated yet.

`m2c` combines the recovered M1 runtime (`m1src/rt.h`), a combined `_start` /
`sys4` / `thread_rfork` / note trampoline (`m2c/crt0.s`), the M2.1 freestanding
libc (`m2b/libc.cc`), and the M2.0 GC page allocator (`m2/pages.h`). It checks
native `argc`/`argv`, memory/string primitives, file I/O, `seek`, page mapping
and decommit across 8 threads, `thread_local`, and the pre-existing `end`
symbol in one binary.

## Recovered M1 source verification

The M1 sources came from `/home/jxstkxrsty/Downloads/gecko9-m1-sources.zip`
(7 files, SHA-256
`3934f41152dd3773c1d9975932fb149007573905457460cb7ca5e65532d000e5`) and were
copied byte-for-byte to `m1src/` without modifying the download archive.

Host rebuild:

```
make -C m1src clean
make -C m1src all
```

Built headers:

```
m1   text 896 data 4 bss 590172 entry 0x200030
m12  text 5088 data 64 bss 695992 entry 0x200030
m13  text 2616 data 0 bss 556184 entry 0x200030
```

Native 9front runs of the rebuilt binaries:

```
/tmp/m1src
ok   threads see the creator's stack
ok   mutex: no lost increments
M1.1 PASS
```

```
/tmp/m12src
ok   cond signal: bounded queue
ok   cond broadcast: barrier
ok   thread_local is per thread
M1.2 PASS
```

Both exited with success status. Rebuilt `m13` is byte-identical to the
supplied root `m13` (SHA-1 `b2ba2c365a8db17547cf8e58139b1c2c9694581a`).
Rebuilt `m1`/`m12` differ in hash from the supplied root binaries, which are
earlier builds; the rebuilt binaries pass all native checks.

`make -C m2` now rebuilds `m2a-rebuilt` from `m1src/rt.h` + `m1src/crt0.s` using
the same toolchain and linker script. It is byte-identical to the supplied
`m2/m2a` (SHA-1 `49a4b7225a8abf08440d40af924abb332aae0c22`) and passed natively
with the four M2.0 checks and `M2.0 PASS`.

## Host build (in `m2c/`)

```
make clean && make
```

Build output:

```
text 10760 data 40 bss 728652 entry 0x200030
```

Artifact SHA-1:
`1add1aaa2287916677379f5a5dc9fae0cb3f3a30`.

## Native 9front transfer and run

The host served `m2c` over HTTP on `10.0.2.2:18080`; on the guest:

```
hget -o /tmp/m2c http://10.0.2.2:18080/m2c
chmod +x /tmp/m2c
sha1sum /tmp/m2c
```

Guest SHA-1 matched the host artifact (`1add1aaa...`). Native execution:

```
rm -f /tmp/m2c-test
/tmp/m2c /tmp/m2c-test 7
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
ok   1 MiB chunk, 1 MiB aligned
ok   8 threads: shared growth, zeroed, no overlap, TLS
ok   thread_local is per thread
ok   decommit releases and rezeroes
ok   too large returns null
ok   initialised data segment
M2.2 PASS
```

Exit status was success (empty rc `$status`). The created `/tmp/m2c-test` was
23 bytes. Missing-argument failure path `/tmp/m2c` printed `FAIL` for the three
argument checks, printed `M2.2 FAIL`, and exited with rc-reported status
`m2c 728: m2.2 failed: arguments`.

## Integration details

- `crt0.s` preserves the M1 private-stack TLS slot (`tls_slot`), captures
  `argc`/`argv` from the 9front initial stack before switching to the BSS
  mainstack, and provides `sys4`, `thread_rfork`, and `note_entry`.
- `m2c.cc` calls `set_self(&mainthread)`, exercises `crash_init()` (opens
  `#c/pid`, registers the note handler via `NOTIFY`), starts 8 `rfork(RFMEM)`
  threads, and checks zero-initialized page maps, shared `brk` growth, alignment,
  decommit/re-zeroing, `thread_local` isolation, and `.data`.
- `m2b/libc.cc` supplies `memcpy`/`memmove`/`memset`/`memcmp`, string helpers,
  and `open`/`create`/`read`/`write`/`close`/`seek`; the 9front `seek`
  result-pointer ABI and string-status `exits` ABI are used.
- `m2/plan9.ld`-equivalent `m2c/plan9.ld` provides `end`, which `pages.h` needs
  for its initial `brk` base.

## Remaining limits

- No `malloc`/formatted output/environment/network runtime yet.
- SpiderMonkey and Rust toolchain/source are absent.
- Existing supplied binaries (`m1`, `m12`, `m13`, `m2/m2a`) are preserved.
