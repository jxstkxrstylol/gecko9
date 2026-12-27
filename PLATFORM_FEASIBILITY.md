# Gecko9 Platform Feasibility

**Date:** 2026-12-27  
**Target:** native 9front, `amd64`  
**Status basis:** `REPOSITORY_AUDIT.md`; repository source inspection; host toolchain inventory; existing `probes/RESULTS.txt`; `REPORT.md` references that cannot be re-checked because Firefox and 9front source are absent.

## Scope and Evidence Limits

- **CONFIRMED:** The checked-out repository contains no Firefox, Gecko, SpiderMonkey, NSPR, NSS, mozglue, XPCOM, Necko, or Firefox build-system source.
- **OBSERVED:** `REPORT.md` describes an earlier external inspection of 9front commit `5f9dfc40f` and Firefox commit `878c1c96d8` (164.0a1). Those trees are not present in this repository, so their API/source claims are unverified here.
- **CONFIRMED:** The repository contains small freestanding amd64 runtime prototypes and a.out artifacts. They prove only a narrow local toolchain path, not Firefox feasibility.
- **UNKNOWN:** Exact C++ standard, Rust version, crate inventory, feature flags, and Mozilla build requirements for the selected Firefox revision until the actual source is pinned and inspected.

## Target Architecture and Runtime

- **Architecture:** x86-64 (`amd64`) under native 9front. `REPORT.md:23` and `probes/RESULTS.txt:1` scope all prior work to amd64.
- **Runtime availability:** **OBSERVED:** an active QEMU 8.2.2 VM (`PID 18137`, 2 vCPUs, 2048 MiB) boots a repacked copy of release 11952 (`pc64.bootfs: Thu Jul 30 07:08:11 GMT 2026`, fingerprint `0368af54...`) to a serial `term%` prompt. See `REPOSITORY_AUDIT.md` for the boot-image provenance.
- **Target source:** **BLOCKED:** no 9front kernel/userland source tree is in the repository, so kernel claims in `probes/RESULTS.txt` and `REPORT.md` cannot be verified from source here.
- **Graphics environment:** **CONFIRMED:** the active test VM is serial-only; boot output says `/dev/draw` does not exist and `rio` cannot open a display. A native graphical test environment is not currently provisioned.

## Object Format, Executable Format, and ABI

### Plan 9 a.out target executable

**OBSERVED / CONFIRMED from repository files and headers:**

- `m0/elf2aout.py:5` defines `S_MAGIC = 0x8a97`, 40-byte header, `UTZERO = 0x200000`, and `BIG = 0x200000`.
- Built milestone files (`m0/m0`, `m2/m2a`, `m2b/m2b`, `m2c/m2c`, `m2d/m2d`) begin with the `0x8a97` a.out magic in the observed binary headers.
- The conversion pipeline is: host Clang/GCC → static x86-64 ELF with custom linker script (`m0/plan9.ld`) → Python ELF-to-a.out conversion (`m0/elf2aout.py`).

**Confirmed limitations of `m0/elf2aout.py`:**

- Accepts only static ELF64 x86-64 executables (`elf2aout.py:13-14`).
- Rejects `PT_DYNAMIC` (2), `PT_INTERP` (3), and `PT_TLS` (7) (`elf2aout.py:20-21`).
- Requires exactly two `PT_LOAD` segments: text and data (`elf2aout.py:22-25`).
- Requires text to start just after the 40-byte header and have `memsz == filesz` (`elf2aout.py:27-29`).
- Requires data to start at the next 2 MiB boundary after text (`elf2aout.py:30-31`).
- Emits no symbols, no relocation records, no dynamic metadata, no `.eh_frame`, and no `.fini_array` handling.
- `m0/plan9.ld` places `.text`, `.rodata`, and `.init_array` in the text segment; `.data`/`.bss` in data; discards `.eh_frame`, `.note*`, `.comment` (`m0/plan9.ld:3-16`).
- `m0/m0.cc` manually walks `__init_array_start` to `__init_array_end` to run static constructors (`m0/m0.cc:27-29`).
- **UNKNOWN / BLOCKED:** Whether this converter and layout can carry a Firefox-sized static binary with many sections, alignment constraints, constructors, destructors, and possible unwind metadata. This has not been tested.

### System V user code versus 9front syscall ABI

**OBSERVED in probes and source:**

- `probes/RESULTS.txt:35-37` records that after a 9front syscall, `RBX`, `RBP`, `R12`, and `R13` are zeroed, while `R14`/`R15` survive.
- `m0/crt0.s` wraps syscalls in `sys4`, saving/restoring clobbered registers and placing the syscall number in `RBP` with arguments on the stack (`m0/crt0.s:16-31`). `m1src/crt0.s` repeats this and adds `thread_rfork`.
- `probes/RESULTS.txt:35-37` records that `wrfsbase` traps with invalid opcode: no usable user TLS base register was demonstrated.
- Current compiled C++ uses `-femulated-tls` and a custom `__emutls_get_address` implementation (`m1src/rt.h:126-155`; Makefiles in `m1src/`, `m2*`).
- Current code disables exceptions, RTTI, thread-safe statics, C++ thread-local destructors, red-zone use, and often vector registers:
  - `-fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -mno-red-zone` appears in all milestone Makefiles.
  - Several targets add `-mgeneral-regs-only`; `m3` selectively allows SSE for QuickJS/doubles but `m3` is non-compliant and untracked.
- `REPORT.md:100-103` records note-delivery red-zone behavior and kencc ABI differences (first integer argument in `RBP`, no register clobbers); the 9front source behind those statements is absent.

**Assessment:** **CONFIGURATION_REQUIRED / UNKNOWN:** The narrow syscall bridge works for small tests, but it proves nothing about the full System V ABI surface needed by libc++, SpiderMonkey, Rust `std`, unwinding, TLS destructors, or floating-point/SSE state across notes and threads.

## Toolchain Feasibility

### Host toolchain (confirmed present)

| Tool | Observed version / location | Role |
| :--- | :--- | :--- |
| GCC / G++ | 13.3.0, `/usr/bin/gcc`, `/usr/bin/g++` | Host compiler for `m0`/`m1`; not a target-native 9front compiler |
| Clang / Clang++ | 18.1.3, `/usr/bin/clang`, `/usr/bin/clang++` | Cross-compiles static x86-64 ELF; used by current Makefiles |
| LLD / GNU ld | LLD 18.1.3; GNU ld 2.42 | Static linkers used in current Makefiles |
| Python | 3.12.3 | Host tool for `m0/elf2aout.py` only |
| GNU Make | 4.3 | Host build orchestration |
| QEMU | 8.2.2 | Host emulator for 9front target tests |
| Plan 9port | `/usr/local/plan9`, binaries present, not in PATH | Host experimentation only; not used by repository Makefiles; not native 9front proof |
| Rust | **Absent** (`rustc`, `cargo`, `rustup`, `~/.cargo`, `~/.rustup` absent) | Required for real Firefox per `REPORT.md`; currently unavailable |
| Native 9front tools | **Absent from host PATH** (`6c`, `6l`, `6a`, `6ar`, `kenc` absent) | Target-side compiler/linker not installed or available here |
| Clang C++ stdlib | C++ headers not present for target; current builds use `-nostdlib` and custom minimal headers | No verified libc++/libstdc++ target support |

### C and C++ feasibility

- **CONFIRMED:** Small freestanding C/C++ programs can be statically linked and converted to 9front a.out using Clang/GCC + custom linker script + `elf2aout.py`; source Makefiles and artifacts exist.
- **IMPLEMENTED (prototype only):** `m0` static constructors/vtable test, `m1` threads/TLS/condvars/crash notes, `m2` page allocator, `m2b` minimal libc/file I/O, `m2c` integrated binary, `m2d` formatted output.
- **BLOCKED:** No full C or C++ standard library for the target. Existing `m2b/libc.cc` implements only `memcpy`, `memmove`, `memset`, `memcmp`, `strlen`, `strcmp`, `strncmp`, `strcpy`, raw file wrappers, `say`, and `die`.
- **BLOCKED:** No exception support or stack unwinder; current `-fno-exceptions` and discarded `.eh_frame` mean exception metadata is not built or handled. `REPORT.md:148` explicitly notes libc, libm, libc++, and pthreads still have to be built for the target.
- **BLOCKED:** No confirmed complete threading/TLS runtime for C++ and Rust: current TLS has a hard limit of 16 keys and 4 KiB per thread (`m1src/rt.h:110,142-147`), fixed 64 KiB thread stacks (`m1src/rt.h:110,119`), no TLS destructors, and no full pthread API.
- **BLOCKED:** No verified C++ standard-header/libc++ target build, locale/i18n, filesystem, `<atomic>` runtime beyond compiler atomics, `std::thread`, `std::mutex`, or C++ global destructor handling.
- **UNKNOWN:** Whether the selected Firefox revision requires specific compiler builtins, coroutine/exception features, LTO, sanitizers, or flags not supported by this path. Exact requirement must be read from actual source.

### Rust feasibility

- **BLOCKED:** Rust tooling is not installed on the host and no target triple/standard library for 9front exists in the repository.
- **BLOCKED:** No Firefox Rust sources, vendored crates, `Cargo.lock`, or `third_party/rust` are present; per-crate classification cannot be performed.
- **OBSERVED (external report claim only):** `REPORT.md:147-149` says Gecko requires Rust 1.95 or later and that vendored `libc` had no Plan 9 module; this must be re-verified against the actual pinned Firefox revision.
- **UNKNOWN:** `core`, `alloc`, and `std` feasibility, panic strategy/unwinding, thread-local storage, atomics, allocator hooks, C ABI interop, and build-script host/target behavior are all unproven for 9front.

### Linker and runtime loading feasibility

- **BLOCKED:** No dynamic loader support is implemented. Current outputs are static, non-PIE, two-segment a.out files; `elf2aout.py` rejects dynamic/TLS segments.
- **OBSERVED (external report claim only):** `REPORT.md:119-150` says Firefox has no static `libxul` target, NSS/NSPR can be adapted toward static builds with work, and dynamic loading (`dlopen`, `PR_LoadLibrary`, GTK/GL/media plugins) is unsuitable for Plan 9. These claims require verification against actual Mozilla build files.
- **UNKNOWN:** Static link viability for Firefox, duplicate-symbol handling, constructor ordering, symbol visibility, and large-image a.out generation.
- **BLOCKED:** No elapsed toolchain proof for C++ standard containers/algorithms, RTTI, exceptions/unwinding, static initialization/destruction, TLS, atomics, thread creation/synchronization, C/C++ ABI interop, Rust/C interop, or native executable startup with a meaningful Firefox prerequisite.

## Operating-System Interface Gaps

### Filesystem and namespace

- **IMPLEMENTED (prototype):** raw 9front syscalls `open`, `create`, `read`, `write`, `close`, `seek`, `exits` via `m2b/libc.cc`; error-string helpers and environment-like functions in `m2d` (untracked log only for native pass).
- **BLOCKED:** No Firefox profile/cache/download/temp/config path mapping, no directory enumeration/locking/lock-file strategy, no file-change notification, no memory-mapped file support, and no permissions/namespace design.
- **UNKNOWN:** Semantic differences between Firefox's Linux/Unix filesystem expectations and 9front namespaces, per-user storage, and lock behavior.

### Process management

- **BLOCKED:** No native process launcher/waiter/exec model implemented. No `fork`/`exec`, Unix signal mapping, process environment setup, working-directory semantics, resource limits, or multiprocess lifecycle.
- **OBSERVED (probe):** `rfork(RFPROC|RFMEM|RFNOWAIT)` is used for threads; parent/child stack and segment sharing differ from pthreads (`probes/RESULTS.txt:39-46`). That is not a process-spawn implementation.

### Threads and synchronization

- **IMPLEMENTED (prototype):** rfork-based threads, heap/private stack switching, semaphore-backed mutex, linked-list condition variable using semaphores, emulated TLS slot, note/crash handler that kills peer PIDs (`m1src/rt.h`, `m1src/crt0.s`).
- **LIMITATIONS (confirmed from source/probes):**
  - Fixed 64 KiB stack per thread, no guard pages; segment limit observed as roughly 5 extra segments before exhaustion (`probes/RESULTS.txt:42-46`).
  - Fixed TLS capacity (16 keys, 4 KiB arena) and no destructor support; `-femulated-tls` only.
  - No timed waits/cancellation, no thread priorities/naming, no complete mutex/condvar API, and no validated wake-up scalability for Gecko workloads (`REPORT.md:237-246` open items).
  - `REPORT.md:107-115` recommends a real pthread layer because mozilla::Mutex, SpiderMonkey threading, Rust std, and libc++ call pthreads directly; this does not yet exist.

### Memory and JIT

- **IMPLEMENTED (prototype):** `m2/pages.h` provides 1 MiB-aligned page reservation over `brk` (syscall 24) and release via `segfree` (syscall 32), with 1 GiB address budget (`m2/pages.h:8-73`).
- **OBSERVED (probes/report):** no `mmap`/`mprotect`; segments are executable only after `segflush` applies to the whole segment; flushed data remains writable and executable (no W^X on stock 9front) (`REPORT.md:27-67`; `probes/RESULTS.txt:12-33`).
- **BLOCKED / NATIVE_BACKEND_REQUIRED:** SpiderMonkey executable-memory allocator backend, JIT reserve/commit/decommit policy, GC aligned-map backend, large segment tests, note-handler FPU state, and W^X/security decision. `REPORT.md:50-63` has a proposed design, but no SpiderMonkey integration exists.
- **UNKNOWN:** Whether hundreds-of-MiB segments attach/`segflush` reliably; cross-CPU code patching on real hardware; `segfree` behavior on flushed segments under load; memory pressure behavior.

### Time and system information

- **BLOCKED / UNKNOWN:** No committed monotonic clock, high-resolution timer, sleep/timed-wait, timezone, CPU/memory discovery, or capability query layer exists in the committed runtime. `m2d` implements printf/environment helpers but is not a general Firefox platform layer. Any timing evidence must not assume wall-clock substitutes are acceptable.

### Environment and user services

- **IMPLEMENTED (prototype in m2d):** `getenv`/`putenv` and error-buffer behavior are in `m2d` tests/log, but no native Firefox profile, user directory, locale, language, timezone, service discovery, or temp-storage mapping exists.
- **BLOCKED:** Plan 9 namespace/filesystem conventions have not been mapped for Firefox services.

## Graphics, Widgets, Text, and Input Feasibility

- **CONFIRMED ABSENT:** No Firefox widget backend, libdraw integration, `/dev/draw` window creation, `/dev/mouse` or `/dev/kbd` input routing, clipboard, focus, scrolling, or text-input integration exists in the committed code.
- **CONFIRMED ABSENT:** No Gecko, WebRender, Skia, Cairo, FreeType, Fontconfig, HarfBuzz, or ICU source/port is present in the repository.
- **OBSERVED (external report claim only):** `REPORT.md:140-150` says downstream GTK3 is the only Unix toolkit path in the examined Firefox revision and recommends a new Plan 9 toolkit starting from `widget/headless`, with software rendering.
- **PROHIBITED:** `m3/src/render.cc`, `m3/src/dom.cc`, `m3/src/css.cc`, and `m3/src/layout.cc` are custom rendering/HTML/CSS/layout code using QuickJS and bitmap font; they are not admissible as Firefox rendering or widget integration.
- **BLOCKED:** Active test VM has no `/dev/draw`; software rendering/display validation has not been demonstrated for real Gecko output.

## Networking and Security Feasibility

- **CONFIRMED ABSENT:** No Necko, NSPR socket layer, `/net` TCP/UDP mapping, DNS resolver integration, TLS/NSS backend, certificate database, entropy source, or Firefox networking tests exist in committed code.
- **PROHIBITED:** `m3/src/net.cc` is a custom HTTP/1.x client that explicitly rejects HTTPS because it has no native TLS (`m3/src/net.cc:75-77`). It is not a Necko or NSS substitute.
- **OBSERVED (external report claim only):** `REPORT.md:113-114` notes stock 9front has no `poll` syscall and recommends a reader-process/ring-buffer design for `PR_Poll`; sockets must be mapped to `/net`. Neither is implemented.
- **BLOCKED:** Real HTTP/HTTPS, TLS certificate validation, DNS, redirects/timeouts, entropy, secure memory, and certificate storage cannot be claimed or safely weakened.
- **BLOCKED:** No IPC/multiprocess transport, shared-memory backend, process launching, or sandbox boundary is implemented. `REPORT.md:152-187` notes single-process Firefox still depends on the IPC layer and that stock 9front lacks expected Unix socket/shared-memory mechanisms; any single-process experiment must be labeled experimental and document security gaps.

## Build-System Integration Feasibility

- **BLOCKED:** No `moz.configure`, `moz.build`, target OS detection, compiler/linker configuration, Rust target configuration, feature detection, generated headers, packaging, or dependency setup exists for Plan 9.
- **OBSERVED (external report claim only):** `REPORT.md:144-150` says Firefox's build assumes a shared libxul, GTK3 on Unix, no Plan 9 triplet in `split_triplet`, and no usable target C/C++ library. Those statements need verification against the pinned Firefox source before patches are designed.
- **CONFIRMED:** Current Makefiles only build standalone milestone test executables. There is no Firefox configuration, compilation, linking, or native executable to evaluate against the AGENTS build stages.

## Feasibility Verdict and Concrete Blockers

| Area | Classification | Evidence / blocker |
| :--- | :--- | :--- |
| Small freestanding C/C++ -> a.out toolchain | `CONFIGURATION_REQUIRED` (narrow prototype exists) | `m0/`, `m1src/`, `m2*` Makefiles and a.out artifacts; no full standard library or runtime |
| Full C++ runtime for Firefox | `BLOCKED` | No libc++/libstdc++, exceptions, RTTI, unwinder, destructors, pthreads, or target stdlib |
| Rust target and crates | `BLOCKED` | Host Rust absent; no target std, no vendored Firefox crates/source |
| 9front a.out conversion at Firefox scale | `BLOCKED` / `UNKNOWN` | `elf2aout.py` restricted to two LOAD segments and no dynamic/TLS; large-image test not performed |
| Threads, synchronization, TLS | `NATIVE_BACKEND_REQUIRED` | Prototype only; fixed 64 KiB stacks, 16 TLS keys/4 KiB, no destructors/timed waits/pthreads |
| Memory and JIT executable pages | `NATIVE_BACKEND_REQUIRED` | `brk`/`segfree` prototype; no mmap/mprotect; W^X unavailable; no SpiderMonkey integration |
| Filesystem/process/time/environment | `NATIVE_BACKEND_REQUIRED` | Raw file syscalls only; no Firefox profile mapping, process launch/wait, monotonic timers, or locale/services |
| Graphics/widgets/text | `BLOCKED` | No Gecko/widget/font stack; no display in active VM; custom `m3` renderer prohibited |
| Networking/NSS/TLS | `BLOCKED` | No Necko/NSS/`/net`/poll/tls implementation; custom `m3` HTTP is not allowed and lacks HTTPS |
| IPC/multiprocess/sandbox | `BLOCKED` | No IPC transport/shared-memory/process backend; Linux assumptions do not apply |
| Firefox build integration | `BLOCKED` | Mozilla source absent; no Plan 9 target configuration; no static libxul work |
| `m3` replacement stack | `BLOCKED` (non-compliant) | Custom DOM/CSS/layout/renderer/QuickJS/HTTP; conflicts with core directive |

**Bottom line:** The existing work demonstrates that small freestanding amd64 binaries can be cross-compiled into static a.out files and exercise some 9front syscalls and rfork-based primitives. It does **not** demonstrate that actual Firefox or even its low-level Mozilla dependencies can be built or initialized. Firefox feasibility remains **UNKNOWN/BLOCKED** until the real source revision, Rust/C++ runtimes, complete platform primitives, and build integration are established and tested.

## Required Next Proofs (Not Yet Implemented)

- Pin actual Firefox and 9front source revisions and verify every external claim in `REPORT.md` from those trees.
- Build and natively run a meaningful C++ runtime test: standard containers/algorithms, static construction/destruction, RTTI, exceptions/unwinding, nontrivial TLS destructors, atomics with memory ordering, threads/mutex/condvars, and C/C++ interop.
- Build and natively run a Rust target/library test and Rust/C interop test, or document the exact target/toolchain blocker.
- Prove the ELF-to-a.out pipeline on a large multi-section static image with constructor/destructor metadata and measure memory/load behavior.
- Before any Gecko work: implement and test the real NSPR/mozglue/XPCOM prerequisites, pthread-compatible layer, SpiderMonkey platform allocators, networking/NSS, and Plan 9 widget/graphics backend through actual Mozilla source, never through a replacement engine.
