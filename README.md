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

## 2027 Roadmap

- **Runtime & OS Shim (`M2`–`M3`):** Virtual memory (`segbrk`/`segattach`), clocks, file I/O, and `/net` TCP/UDP sockets.
- **SpiderMonkey JS Shell:** Standalone JavaScript engine execution natively on `9front`.
- **Single-Process Gecko + Software WebRender (`swgl`):** Direct framebuffer rendering to `/dev/draw` with `/dev/mouse` and `/dev/cons` input.
