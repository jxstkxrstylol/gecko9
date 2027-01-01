# gecko9

Native Firefox / Gecko port targeting unmodified stock **9front (`amd64`)** via a freestanding System V → Plan 9 ABI bridge and ELF-to-`a.out` pipeline — no APE, no Linux emulation, and no OS kernel modifications.

## Milestone Status (Verified on Live 2-CPU 9front `amd64`)

| Milestone | Scope | Target Environment | Status |
| :--- | :--- | :--- | :--- |
| **Stage 1** | Stock `9front` `amd64` ABI probes (`RARG`, syscall register clobbers, stack alignment) & QEMU harness | `9front-11952.amd64` | **PASS** |
| **M0** | ELF-to-`a.out` converter, `.init_array` global C++ constructors, vtables, `.data`/`.bss`, `R12` syscall preservation | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M1.1** | `rfork(RFPROC\|RFMEM)` heap-stack threads & contended mutexes (8 threads × 200k increments) | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M1.2** | Condition variables (`cond_signal` bounded queue, `cond_broadcast` barrier) & private-stack C++ `thread_local` | `9front-11952.amd64` (2 vCPUs) | **PASS (20/20)** |
| **M1.3** | Note / kill-on-crash propagation across `rfork` thread groups | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M2.0 (`m2a`)** | `brk` shared-memory growth, 1 MiB-aligned SpiderMonkey GC chunks & `segfree` release | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M2.1 (`m2b`)** | Native `argc`/`argv` entry, freestanding string/memory primitives, raw file I/O (`open`/`create`/`read`/`write`/`seek`/`close`), `exits` | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M2.2 (`m2c`)** | Recovered M1 runtime + M2.1 startup/libc + M2.0 page allocator across 8 `rfork` threads and `thread_local` | `9front-11952.amd64` (2 vCPUs) | **PASS** |
| **M2.3 (Rust PAL & `mio`)** | Native `x86_64-unknown-plan9` Rust `std` PAL overlay (`panic=abort` sysroot) & `/net` TCP listener readiness/`mio` accept tests | 9front-11952.amd64 (2 vCPUs) | **PASS** |
| **M3 (SpiderMonkey Shell)** | Standalone Mozilla SpiderMonkey JS shell (`/tmp/js`), 50k-object `gc()` stress test, `jit-test` subset (`125` listed: 0 failed, 6 skipped), and `jstests` subset (`141` collected: 0 failed, 1 skipped) | 9front-11952.amd64 (2 vCPUs) | **PASS** |

## Source and Artifact Notes

- The original M1 runtime source was recovered from
  `/home/jxstkxrsty/Downloads/gecko9-m1-sources.zip` (7 files, SHA-256
  `3934f41152dd3773c1d9975932fb149007573905457460cb7ca5e65532d000e5`) and
  copied byte-for-byte to `m1src/`. The download archive and existing milestone
  binaries remain untouched.
- `make -C m1src clean all` rebuilds `m1`, `m12`, and `m13`. Rebuilt `m13` is
  byte-identical to the existing `m13`; rebuilt `m1` and `m12` pass the native
  M1.1/M1.2 checks (the supplied root `m1`/`m12` are earlier binaries).
- `m2/Makefile` now builds `m2a-rebuilt` from `../m1src/rt.h` and
  `../m1src/crt0.s`; the result is byte-identical to the supplied `m2a`
  (SHA-1 `49a4b7225a8abf08440d40af924abb332aae0c22`) and passes the native
  M2.0 checks. Supplied `m2/m2a` and root `m1` are preserved.
- `m2b` is a self-contained M2.1 startup/libc/file-I/O slice; it builds from
  source and passes native 9front checks.
- `m2c` integrates the recovered M1 runtime, M2.1 freestanding libc, and M2.0
  page allocator, with native `argc`/`argv` entry, threads, emulated TLS,
  crash handling, and file syscalls. See `m2/TEST_RESULTS.md`,
  `m2b/TEST_RESULTS.md`, and `m2c/TEST_RESULTS.md` for native evidence.
- `m2d` and `rust/` implement the `x86_64-unknown-plan9` Rust `std` PAL overlay (`panic=abort` sysroot) and native `/net` TCP listener readiness / `mio` accept support.
- `js/` builds and verifies the standalone Mozilla SpiderMonkey JS shell (`/tmp/js`), 50k-object `gc()` stress test, and `jit-test` / `jstests` suites natively on live 9front.

## 2027 Roadmap

- **Runtime & OS Shim (`M2`–`M3`):** Virtual memory (`segbrk`/`segattach`), clocks, file I/O, and `/net` TCP/UDP sockets (`M2.0` GC pages, `M2.1` startup/file I/O, and `M2.2` integrated runtime are verified).
- **SpiderMonkey JS Shell:** Standalone JavaScript engine execution natively on `9front`.
- **Single-Process Gecko + Software WebRender (`swgl`):** Direct framebuffer rendering to `/dev/draw` with `/dev/mouse` and `/dev/cons` input.

### Recent Updates
- **M2.3:** Native compatibility work and automated QEMU serial testing.
- **Firefox 164 & Rust Audit:** Mapped `std` PAL, POSIX (`pthread`/`mmap`/`poll`), and ELF-to-`a.out` requirements.
- **JS Runtime Fixes (2026-12/2027-01):** Plan 9 POSIX timezone support (patch 0011) fixed the Date tests; cc9 active-allocation ceiling (`/env/GECKO9_MAX_MEM`, default 384 MiB) and rope-substring fallback (patch 0012) fixed the OOM tests. Both documented JS test subsets now pass with zero failures and zero kernel OOM kills; full-tree `jsapi-tests` and JIT remain blocked/unvalidated.
