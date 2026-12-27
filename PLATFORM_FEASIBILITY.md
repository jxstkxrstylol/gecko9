# Gecko9 Platform Feasibility

**Date:** 2026-12-27  
**Last revised:** 2026-12-27 (verified against pinned external Firefox `878c1c96…`, extracted stock 9front release 11952 source, and host Rust/9front probes)  
**Target:** native 9front, `amd64`  
**Status basis:** `REPOSITORY_AUDIT.md`; repository source inspection; pinned external Firefox checkout `/home/jxstkxrsty/firefox-878c1c96`; extracted 9front source `/home/jxstkxrsty/9front-source-11952`; Rust probe artifacts `/home/jxstkxrsty/rust-9front-probe`; host toolchain inventory; existing `probes/RESULTS.txt`.

## Scope and Evidence Limits

- **CONFIRMED:** The checked-out repository contains no Firefox, Gecko, SpiderMonkey, NSPR, NSS, mozglue, XPCOM, Necko, or Firefox build-system source. A complete clean Firefox checkout is pinned **outside** the repository at `/home/jxstkxrsty/firefox-878c1c96` (branch `pinned`, HEAD `878c1c96d85577adc5109424749cafb2035bdb83`, version `164.0a1`).
- **CONFIRMED:** Stock 9front release 11952 source is extracted at `/home/jxstkxrsty/9front-source-11952`; kernel, libc, APE, and compiler/linker source statements below are verified from that tree. This is source inspection, not a live native execution test.
- **CONFIRMED:** The repository contains small freestanding amd64 runtime prototypes and a.out artifacts. They prove only a narrow local toolchain path, not Firefox feasibility.
- **CONFIRMED:** Pinned Firefox requires Rust `1.95.0` (`Cargo.toml:160`, `python/mozboot/mozboot/util.py:23`), has 904 locked packages and 632 vendored crate directories, and `rust.configure` requires a target in `rustc --print target-list` plus a working target `std` `println!` compile. Host Rust probes (stable `1.101.0`, nightly `1.103.0-nightly`) have no built-in Plan 9 target; a custom target compiles `core`+`alloc` to ELF64 but full `std` fails in `libc`.
- **UNKNOWN / BLOCKED:** No native 9front Rust executable, no Firefox build/configure run, and no live native 9front execution test has been demonstrated. No QEMU/9front VM process was running at final check.

## Target Architecture and Runtime

- **Architecture:** x86-64 (`amd64`) under native 9front. `REPORT.md:23` and `probes/RESULTS.txt:1` scope all prior work to amd64.
- **Runtime availability:** **OBSERVED (historical):** earlier in the session a QEMU 8.2.2 VM (`PID 18137`, 2 vCPUs, 2048 MiB) booted a repacked copy of release 11952 (`pc64.bootfs: Thu Jul 30 07:08:11 GMT 2026`, fingerprint `0368af54...`) to a serial `term%` prompt. **Current:** no QEMU or `tools/p9.py` process was running at final check. See `REPOSITORY_AUDIT.md` for boot-image provenance.
- **Target source:** **CONFIRMED (extracted outside repo):** stock 9front release 11952 source is at `/home/jxstkxrsty/9front-source-11952`; kernel/exec and libc/APE claims below are verified from that tree. A live native test environment is not currently running.
- **Graphics environment:** **CONFIRMED (historical):** the earlier VM was serial-only; boot output said `/dev/draw` does not exist and `rio` cannot open a display. No graphical target environment has been demonstrated or is currently running.

## Object Format, Executable Format, and ABI

### Plan 9 a.out target executable

**OBSERVED / CONFIRMED from repository files, 9front source, and headers:**

- `m0/elf2aout.py:5` defines `S_MAGIC = 0x8a97`, 40-byte header, `UTZERO = 0x200000`, and `BIG = 0x200000`.
- Built milestone files (`m0/m0`, `m2/m2a`, `m2b/m2b`, `m2c/m2c`, `m2d/m2d`) begin with the `0x8a97` a.out magic in the observed binary headers.
- The conversion pipeline is: host Clang/GCC → static x86-64 ELF with custom linker script (`m0/plan9.ld`) → Python ELF-to-a.out conversion (`m0/elf2aout.py`).
- **CONFIRMED (9front source):** the stock 9front amd64 kernel accepts Plan 9 a.out headers: `sys-src/9/pc64/dat.h:32` defines `AOUT_MAGIC (S_MAGIC)`, and `sys-src/9/port/sysproc.c:391-392` reads the `Exec` header and breaks for a binary only when `magic == AOUT_MAGIC` (otherwise treating the file as a `#!` script or failing with `Ebadexec`). ELF executables are not accepted by this loader path.
- **CONFIRMED (host probes):** Rust custom-target `core`/`alloc` build artifacts and `clang --target=x86_64-unknown-plan9` objects are ELF64 relocatable files (`readelf -h`), not Plan 9 object files. Stock 9front `6l`/`6c`/`6a` source contains no ELF handling (`grep -RInE '\bELF\b|ELFMAG' sys-src/cmd/6l sys-src/cmd/6c sys-src/cmd/6a` returns no matches).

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
  - Several targets add `-mgeneral-regs-only`; `m3` (if restored from its earlier state) selectively allowed SSE for QuickJS/doubles but `m3` is non-compliant and its source is currently absent; only ignored build artifacts remain.
- `REPORT.md:100-103` records note-delivery red-zone behavior and kencc ABI differences (first integer argument in `RBP`, no register clobbers); the extracted 9front source at `/home/jxstkxrsty/9front-source-11952` makes this inspectable, but these specific ABI claims were not re-verified in this pass.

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
| QEMU | 8.2.2 | Host emulator for 9front target tests; no QEMU process was running at final check |
| Plan 9port | `/usr/local/plan9`, binaries present, not in PATH | Host experimentation only; not used by repository Makefiles; not native 9front proof |
| Rust (host) | Isolated at `/home/jxstkxrsty/rust-9front-probe/{rustup,cargo}`, not on `PATH`: stable `1.101.0 (4fe83d837 2026-12-22)`, nightly `1.103.0-nightly (087137af9 2026-12-26)`, LLVM 23.1.8, `rust-src-1.101.0` | Host probes only; no built-in Plan 9 target; `core`+`alloc` compile for custom target to ELF64; full `std` blocked |
| Native 9front tools | Not on host `PATH`; stock ISO `/amd64/bin` has `6c`, `6l`, `ape`, `pcc`, `yacc`; no `rustc`/`cargo`/`gcc`/`clang`; `6c`/`6l`/`6a` source under `/home/jxstkxrsty/9front-source-11952/sys-src/cmd` | Target-side compiler/linker not available as a Rust toolchain; native object format/ABI differs from ELF/System V |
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

**Confirmed Firefox requirements and dependency facts (from pinned checkout `/home/jxstkxrsty/firefox-878c1c96`):**

- **CONFIRMED:** Firefox requires Rust `1.95.0` (`Cargo.toml:160`; `python/mozboot/mozboot/util.py:23`).
- **CONFIRMED:** `Cargo.lock` has 904 locked packages; `third_party/rust` has 632 directories; vendored `libc` is `0.2.186` with zero `plan9`/`9front` references; the entire `third_party/rust` tree has zero `plan9`/`9front` references in `.rs`/`.toml` files; 82 locked packages depend directly on `libc`.
- **CONFIRMED:** `build/moz.configure/rust.configure` requires the target to appear in `rustc --print target-list` (line 308; dies at line 488 with `Don't know how to translate {} for rustc`) and `assert_rust_compile` (lines 497–581) requires a working Rust `std` compile for host and target, using `println!("Hello world")` (line 505).
- **CONFIRMED:** Firefox contains no Plan 9 Rust target/backend; Plan 9 mentions outside `third_party/rust` exist only in `config.guess`/`config.sub` under `nsprpub/build/autoconf`, `intl/icu/source`, and `build/autoconf`.

**Confirmed host Rust probe results (`/home/jxstkxrsty/rust-9front-probe`):**

- **CONFIRMED:** Stable `rustc 1.101.0 (4fe83d837 2026-12-22)` and nightly `rustc 1.103.0-nightly (087137af9 2026-12-26)` (both LLVM 23.1.8) are installed in an isolated `RUSTUP_HOME`/`CARGO_HOME`, not on global `PATH`.
- **CONFIRMED:** Neither toolchain has a built-in Plan 9 target: `rustc +stable --print target-list` has 336 entries and zero matches for `plan9`/`9front`; nightly also has zero matches. `rustc +stable --target x86_64-unknown-plan9 --print cfg` fails with `error loading target specification: could not find specification for target "x86_64-unknown-plan9"`.
- **CONFIRMED:** Upstream `rust-src-1.101.0` `library/std/src/sys/pal/mod.rs` dispatches `unix => mod unix` and otherwise `mod unsupported`; there is no Plan 9 PAL. Its vendored `library/vendor/libc-0.2.191` has zero `plan9`/`9front` references.
- **CONFIRMED:** Custom target spec `/home/jxstkxrsty/rust-9front-probe/plan9.json` sets `os: "plan9"`, `target-family: ["unix"]`, `llvm-target: "x86_64-unknown-plan9"`, `panic-strategy: "abort"`, `has-thread-local: false`, `disable-redzone: true`. `rustc +nightly --target plan9.json -Zunstable-options --print cfg` reports `target_os="plan9"`, `target_family="unix"`, `target_object_format="elf"`, `target_pointer_width="64"`, `panic="abort"`.
- **CONFIRMED (`core`+`alloc` only):** `cargo +nightly build -Z build-std=core,alloc -Z json-target-spec --target .../plan9.json` succeeds; log at `/home/jxstkxrsty/rust-9front-probe/build-core-alloc.log` (`compiler_builtins`, `core`, `alloc`, `core_alloc_probe`). Extracted objects are ELF64 x86-64 relocatable (`readelf -h`).
- **CONFIRMED (`std` failure):** Full `std` build fails compiling `libc v0.2.191` with `error[E0432]: unresolved import unistd` at `.../libc-0.2.191/src/new/mod.rs:290:17`; log at `/home/jxstkxrsty/rust-9front-probe/build-std-full.log`.
- **CONFIRMED (PAL/POSIX gap):** Choosing `target-family: ["unix"]` routes `std` to the Unix PAL, which assumes APIs absent or incompatible on stock 9front. Inspected `std` unix sources use `pthread_create`/`pthread_key_*`, `clock_gettime`/`nanosleep`, `fork`/`posix_spawn`/`exec*`/`waitpid`/`pipe2`/`dup2`/`kill`/`sigaction`, socket/getaddrinfo/poll/fcntl, `mkdirat`/`renameat`/`unlinkat`/`openat`/`fstatat`, `malloc`/`posix_memalign`, `getenv`/`setenv`, `dlsym`, etc. Stock 9front APE headers lack `pthread.h`, `sys/mman.h`, `poll.h`, `sys/epoll.h`, `semaphore.h`, `dlfcn.h`, and APE has no `clock_gettime`; native 9front provides `rfork`, `rendezvous`, semaphores, `nsec`, `/net` dialing, and raw file APIs, which require a dedicated PAL/backend rather than stock Unix `std`.
- **UNKNOWN / BLOCKED:** Object linking and native execution: rustc emits ELF64 objects, stock 9front loads a.out (`AOUT_MAGIC`/`S_MAGIC`), `6l` has no ELF support, `elf2aout.py` handles only simple static two-PT_LOAD executables, and no Rust object has been linked into a native a.out executable or executed on 9front. Per-crate 9front compatibility, panic/unwind behavior, atomics, TLS (`has-thread-local: false` in probe), allocator hooks, and Rust/C ABI interop remain unproven.

### Linker and runtime loading feasibility

- **BLOCKED:** No dynamic loader support is implemented. Current outputs are static, non-PIE, two-segment a.out files; `elf2aout.py` rejects dynamic/TLS segments. Stock 9front APE lacks `dlfcn.h` and has no `dlopen`/`dlsym` compatibility module; native 9front has no generic ELF dynamic loader.
- **CONFIRMED (target loader):** `sys-src/9/port/sysproc.c:391-392` requires `AOUT_MAGIC`; `sys-src/9/pc64/dat.h:32` sets it to `S_MAGIC`. `6l`/`6c`/`6a` source has no ELF handling. Rust custom-target objects are ELF64 relocatable, so a conversion/linking path to Plan 9 object/a.out format is required and does not exist.
- **OBSERVED (external report claim only):** `REPORT.md:119-150` says Firefox has no static `libxul` target, NSS/NSPR can be adapted toward static builds with work, and dynamic loading (`dlopen`, `PR_LoadLibrary`, GTK/GL/media plugins) is unsuitable for Plan 9. These specific Firefox build-file claims require verification against the pinned Mozilla source.
- **UNKNOWN:** Static link viability for Firefox, duplicate-symbol handling, constructor ordering, symbol visibility, and large-image a.out generation.
- **BLOCKED:** No executed toolchain proof for C++ standard containers/algorithms, RTTI, exceptions/unwinding, static initialization/destruction, TLS, atomics, thread creation/synchronization, C/C++ ABI interop, Rust/C interop, or native executable startup with a meaningful Firefox prerequisite.

## Operating-System Interface Gaps

### Verified 9front source facts (stock release 11952)

- **CONFIRMED:** `sys-src/libc/9syscall/sys.h` defines `RFORK=19`, `SEGATTACH=30`, `SEGDETACH=31`, `SEGFREE=32`, `SEGFLUSH=33`, `RENDEZVOUS=34`, `SEMACQUIRE=37`, `SEMRELEASE=38`, `TSEMACQUIRE=52`, and `_NSEC=53`; it has no `mmap`, `mprotect`, `poll`, or `epoll` syscalls.
- **CONFIRMED:** Native `sys-include/libc.h` exposes `rfork`, `rendezvous`, `semacquire`/`semrelease`/`tsemacquire`, `qlock`, `dial`/`announce`/`listen`/`accept`, `open`/`read`/`stat`/`dirread`, `nsec`/`time`, `getenv`/`putenv`, and `notify`/`atnotify`.
- **CONFIRMED:** APE headers under `sys-include/ape` are missing `pthread.h`, `sys/mman.h`, `poll.h`, `sys/epoll.h`, `semaphore.h`, and `dlfcn.h`; no `clock_gettime` declaration/implementation was found under `sys-include/ape` or `sys-src/ape`. APE does provide `sys/socket.h`, `netdb.h`, `select.h`, `sys/stat.h`, and compatibility sources (`fork.c`, `signal.c`, `exec*`, `wait.c`, socket/`getaddrinfo`), but not pthreads/mmap/poll/epoll/semaphores/dlfcn.
- **CONFIRMED:** The stock ISO `/amd64/bin` has `6c`, `6l`, `ape`, `pcc`, `yacc`, but no `rustc`, `cargo`, `gcc`, or `clang`.
- **LIMITATION:** All of the above is source inspection from the extracted ISO; no live native test was run for these Rust/platform findings.

### Filesystem and namespace

- **IMPLEMENTED (prototype):** raw 9front syscalls `open`, `create`, `read`, `write`, `close`, `seek`, `exits` via `m2b/libc.cc`; error-string helpers and environment-like functions in `m2d` (tracked `m2d/native.log` records M2.3 PASS; not re-run by audit).
- **BLOCKED:** No Firefox profile/cache/download/temp/config path mapping, no directory enumeration/locking/lock-file strategy, no file-change notification, no memory-mapped file support, and no permissions/namespace design.
- **CONFIRMED (9front source):** native libc provides raw file APIs, `dirread`, `stat`, etc. (`sys-include/libc.h`); APE provides `sys/stat.h` and some POSIX wrappers but lacks `sys/mman.h`; Rust `std` Unix PAL uses `openat`/`fstatat`/`mkdirat`/`renameat`/`unlinkat`, which require a target mapping/backend.
- **UNKNOWN:** Semantic differences between Firefox's Linux/Unix filesystem expectations and 9front namespaces, per-user storage, and lock behavior.

### Process management

- **BLOCKED:** No native process launcher/waiter/exec model implemented for Firefox/Rust. No POSIX `fork`-based spawn/wait/signal model exists in the repository; stock 9front uses `rfork`/`exec`-style primitives and notes, not Unix `fork`/`waitpid`/`sigaction`.
- **OBSERVED (probe):** `rfork(RFPROC|RFMEM|RFNOWAIT)` is used for threads; parent/child stack and segment sharing differ from pthreads (`probes/RESULTS.txt:39-46`). That is not a process-spawn implementation.

### Threads and synchronization

- **IMPLEMENTED (prototype):** rfork-based threads, heap/private stack switching, semaphore-backed mutex, linked-list condition variable using semaphores, emulated TLS slot, note/crash handler that kills peer PIDs (`m1src/rt.h`, `m1src/crt0.s`).
- **CONFIRMED (9front source):** native syscalls include `RFORK`, `RENDEZVOUS`, `SEMACQUIRE`/`SEMRELEASE`, `TSEMACQUIRE`; native libc exposes `rfork`, `rendezvous`, `semacquire`/`semrelease`/`tsemacquire`, `qlock`; APE does **not** provide `pthread.h`/`semaphore.h`.
- **LIMITATIONS (confirmed from source/probes):**
  - Fixed 64 KiB stack per thread, no guard pages; segment limit observed as roughly 5 extra segments before exhaustion (`probes/RESULTS.txt:42-46`).
  - Fixed TLS capacity (16 keys, 4 KiB arena) and no destructor support; `-femulated-tls` only; custom target probe sets `has-thread-local: false`.
  - No timed waits/cancellation, no thread priorities/naming, no complete mutex/condvar API, and no validated wake-up scalability for Gecko workloads (`REPORT.md:237-246` open items).
  - `REPORT.md:107-115` recommends a real pthread layer because mozilla::Mutex, SpiderMonkey threading, Rust std, and libc++ call pthreads directly; this does not yet exist. Rust `std` Unix PAL expects `pthread_create`/`pthread_key_*`/condvars/mutexes (`library/std/src/sys/pal/unix`, `thread/unix.rs`), confirming the need for a dedicated backend or PAL.

### Memory and JIT

- **IMPLEMENTED (prototype):** `m2/pages.h` provides 1 MiB-aligned page reservation over `brk` (syscall 24) and release via `segfree` (syscall 32), with 1 GiB address budget (`m2/pages.h:8-73`).
- **OBSERVED (probes/report + 9front source):** no `mmap`/`mprotect` syscalls in `sys-src/libc/9syscall/sys.h`; segments are executable only after `segflush` applies to the whole segment; flushed data remains writable and executable (no W^X on stock 9front) (`REPORT.md:27-67`; `probes/RESULTS.txt:12-33`). Rust `std` Unix PAL expects `mmap`/`mprotect` and `posix_memalign`; those require a dedicated target backend/PAL.
- **BLOCKED / NATIVE_BACKEND_REQUIRED:** SpiderMonkey executable-memory allocator backend, JIT reserve/commit/decommit policy, GC aligned-map backend, large segment tests, note-handler FPU state, and W^X/security decision. `REPORT.md:50-63` has a proposed design, but no SpiderMonkey integration exists.
- **UNKNOWN:** Whether hundreds-of-MiB segments attach/`segflush` reliably; cross-CPU code patching on real hardware; `segfree` behavior on flushed segments under load; memory pressure behavior.

### Time and system information

- **CONFIRMED (9front source):** native libc provides `nsec()` (`sys-include/libc.h:388`, `sys-src/libc/9sys/nsec.c`, reading `/dev/bintime`) and `time()`; APE `time.h` declares `nanosleep` (`sys-include/ape/time.h:60`, `sys-src/ape/lib/ap/posix/nanosleep.c`) but no `clock_gettime`/`clock_nanosleep`/`CLOCK_MONOTONIC`. Rust `std` Unix PAL calls `clock_gettime`/`nanosleep` and libc `timespec`; a Plan 9 PAL/backend or compatibility implementation is required.
- **BLOCKED / UNKNOWN:** No committed monotonic clock, high-resolution timer, sleep/timed-wait, timezone, CPU/memory discovery, or capability query layer exists in the committed runtime. `m2d` implements printf/environment helpers but is not a general Firefox platform layer. Any timing evidence must not assume wall-clock substitutes are acceptable.

### Environment and user services

- **IMPLEMENTED (prototype in m2d):** `getenv`/`putenv` and error-buffer behavior are in `m2d` tests/log, but no native Firefox profile, user directory, locale, language, timezone, service discovery, or temp-storage mapping exists.
- **BLOCKED:** Plan 9 namespace/filesystem conventions have not been mapped for Firefox services.

## Graphics, Widgets, Text, and Input Feasibility

- **CONFIRMED ABSENT:** No Firefox widget backend, libdraw integration, `/dev/draw` window creation, `/dev/mouse` or `/dev/kbd` input routing, clipboard, focus, scrolling, or text-input integration exists in the committed code.
- **CONFIRMED ABSENT:** No Gecko, WebRender, Skia, Cairo, FreeType, Fontconfig, HarfBuzz, or ICU source/port is present in the repository.
- **OBSERVED (external report claim only):** `REPORT.md:140-150` says downstream GTK3 is the only Unix toolkit path in the examined Firefox revision and recommends a new Plan 9 toolkit starting from `widget/headless`, with software rendering.
- **PROHIBITED:** The earlier-observed `m3/src/render.cc`, `m3/src/dom.cc`, `m3/src/css.cc`, and `m3/src/layout.cc` (source now absent; only ignored build artifacts remain) were custom rendering/HTML/CSS/layout code using QuickJS and bitmap font; they are not admissible as Firefox rendering or widget integration.
- **BLOCKED:** The earlier test VM had no `/dev/draw` and no VM was running at final check; software rendering/display validation has not been demonstrated for real Gecko output.

## Networking and Security Feasibility

- **CONFIRMED ABSENT:** No Necko, NSPR socket layer, `/net` TCP/UDP mapping, DNS resolver integration, TLS/NSS backend, certificate database, entropy source, or Firefox networking tests exist in committed code.
- **CONFIRMED (9front source):** APE provides `sys/socket.h`, `netdb.h`, selective `fork.c`/`signal.c`/`exec*`/`wait.c` and socket/`getaddrinfo` code, but lacks `pthread.h`, `sys/mman.h`, `poll.h`, `sys/epoll.h`, `semaphore.h`, `dlfcn.h`; native libc provides `/net` dial/announce/listen/accept; the syscall table has no `poll`/`epoll`. Rust `std` Unix net code uses `socket`, `connect`, `getaddrinfo`, `poll`, `fcntl`, `SOCK_CLOEXEC`, etc., requiring a target backend/PAL.
- **PROHIBITED:** The earlier-observed `m3/src/net.cc` (source now absent) was a custom HTTP/1.x client that explicitly rejected HTTPS because it had no native TLS (`m3/src/net.cc:75-77`). It is not a Necko or NSS substitute.
- **OBSERVED (verified from 9front source):** Stock 9front has no `poll` syscall (`sys-src/libc/9syscall/sys.h`); `REPORT.md:113-114` recommends a reader-process/ring-buffer design for `PR_Poll`, and sockets must be mapped to `/net`. Neither is implemented.
- **BLOCKED:** Real HTTP/HTTPS, TLS certificate validation, DNS, redirects/timeouts, entropy, secure memory, and certificate storage cannot be claimed or safely weakened.
- **BLOCKED:** No IPC/multiprocess transport, shared-memory backend, process launching, or sandbox boundary is implemented. `REPORT.md:152-187` notes single-process Firefox still depends on the IPC layer and that stock 9front lacks expected Unix socket/shared-memory mechanisms; any single-process experiment must be labeled experimental and document security gaps.

## Build-System Integration Feasibility

- **BLOCKED:** No `moz.configure`, `moz.build`, target OS detection, compiler/linker configuration, Rust target configuration, feature detection, generated headers, packaging, or dependency setup exists for Plan 9 in the pinned Firefox source, and no Plan 9 target configuration has been written.
- **CONFIRMED (pinned Firefox source):** `browser/config/version.txt` is `164.0a1`; `Cargo.toml:160`/`python/mozboot/mozboot/util.py:23` require Rust `1.95.0`; `build/moz.configure/rust.configure` requires a target present in `rustc --print target-list` (lines 308, 488) and a working target `std` `println!` compile (lines 497–581). The pinned tree has 904 locked packages, 632 `third_party/rust` directories, and zero `plan9`/`9front` references in `third_party/rust` or its vendored `libc 0.2.186`.
- **OBSERVED (external report claim only):** `REPORT.md:144-150` says Firefox's build assumes a shared libxul, GTK3 on Unix, no Plan 9 triplet in `split_triplet`, and no usable target C/C++ library. Those remaining claims need verification against the pinned Firefox source before patches are designed.
- **CONFIRMED:** Current Makefiles only build standalone milestone test executables. There is no Firefox configuration, compilation, linking, or native executable to evaluate against the AGENTS build stages.

## Feasibility Verdict and Concrete Blockers

| Area | Classification | Evidence / blocker |
| :--- | :--- | :--- |
| Small freestanding C/C++ -> a.out toolchain | `CONFIGURATION_REQUIRED` (narrow prototype exists) | `m0/`, `m1src/`, `m2*` Makefiles and a.out artifacts; no full standard library or runtime |
| Full C++ runtime for Firefox | `BLOCKED` | No libc++/libstdc++, exceptions, RTTI, unwinder, destructors, pthreads, or target stdlib |
| Rust host toolchain | `CONFIGURATION_REQUIRED` (present in isolation) | stable 1.101.0 / nightly 1.103.0-nightly, LLVM 23.1.8; not on PATH; no built-in Plan 9 target |
| Rust target/std and Firefox crates | `BLOCKED` | No built-in Plan 9 target or PAL in rustc 1.101.0/1.103.0-nightly; `rust-src` has no plan9 PAL; full `std` fails in `libc 0.2.191` (`unresolved import unistd`); only `core`+`alloc` compile for custom target to ELF64; Firefox requires Rust 1.95.0 and 904 locked packages/632 vendored dirs with zero plan9 refs; `rust.configure` requires target-list match + `std` `println!` compile; no native execution |
| 9front a.out conversion at Firefox scale | `BLOCKED` / `UNKNOWN` | Kernel loads `AOUT_MAGIC` a.out (`sysproc.c:391-392`, `dat.h:32`); `6l` has no ELF support; Rust emits ELF64; `elf2aout.py` restricted to two LOAD segments and no dynamic/TLS; large-image/Rust link test not performed |
| Threads, synchronization, TLS | `NATIVE_BACKEND_REQUIRED` | Prototype only; fixed 64 KiB stacks, 16 TLS keys/4 KiB, no destructors/timed waits/pthreads; APE lacks `pthread.h`/`semaphore.h`; native `rfork`/rendezvous/semaphores exist; Rust Unix PAL expects pthreads |
| Memory and JIT executable pages | `NATIVE_BACKEND_REQUIRED` | `brk`/`segfree` prototype; no `mmap`/`mprotect` syscalls; W^X unavailable; no SpiderMonkey integration; Rust Unix PAL expects mmap/mprotect |
| Filesystem/process/time/environment | `NATIVE_BACKEND_REQUIRED` | Raw file syscalls only; no Firefox profile mapping, process launch/wait, monotonic timers, or locale/services; 9front has `nsec()` and `/net` but APE lacks `clock_gettime`, `fork`/`poll`/`mmap`/`pthread`/`dlfcn`; Rust Unix PAL expects POSIX APIs |
| Graphics/widgets/text | `BLOCKED` | No Gecko/widget/font stack; earlier VM had no `/dev/draw`; no VM currently running; earlier `m3` renderer prohibited |
| Networking/NSS/TLS | `BLOCKED` | No Necko/NSS/`/net`/poll/tls implementation; stock 9front has no `poll` syscall; earlier `m3` HTTP is not allowed and lacked HTTPS |
| IPC/multiprocess/sandbox | `BLOCKED` | No IPC transport/shared-memory/process backend; Linux assumptions do not apply |
| Firefox build integration | `BLOCKED` | Source pinned externally (`878c1c96…`, `164.0a1`) but no Plan 9 target configuration, no Rust target/std, no static libxul build; `rust.configure` fails target detection today |
| `m3` replacement stack | `BLOCKED` (non-compliant) | Earlier snapshot was custom DOM/CSS/layout/renderer/QuickJS/HTTP; source currently absent, only ignored build artifacts/empty evidence remain; conflicts with core directive |

**Bottom line:** Small freestanding amd64 binaries can be cross-compiled to static a.out and exercise some 9front syscalls/rfork primitives. The pinned Firefox source is verified (`878c1c96…`, `164.0a1`, Rust `1.95.0`, 904 locked packages) and stock 9front source confirms a.out executables, no `mmap`/`mprotect`/`poll` syscalls, and missing POSIX/APE APIs. Host Rust probes show `core`+`alloc` compile for a custom Plan 9 target to ELF64, but full `std` fails in `libc` on `unistd`; no Rust artifact has been linked to a.out or executed natively on 9front. Firefox feasibility remains **BLOCKED** until the Rust `std`/PAL/libc, object-format/linker, and native execution prerequisites are resolved and tested.

## Required Next Proofs (Not Yet Implemented)

- Resolve the Rust/9front target strategy: either add a genuine Plan 9 target + `std` PAL/libc backend in Rust or build a documented no_std runtime with a compatibility layer; ensure `rustc --print target-list` recognizes the target and `std` compiles (`println!`) as required by `rust.configure`, or document precisely why Firefox's Rust requirement cannot be met.
- Produce and natively execute a minimal Rust program (including `std` `println!` if claiming std support) on 9front: emit/convert/link objects to Plan 9 a.out (or another loader-accepted format), run in a live 9front VM, record raw output and commands; extend to Rust/C interop.
- Build and natively run a meaningful C++ runtime test: standard containers/algorithms, static construction/destruction, RTTI, exceptions/unwinding, nontrivial TLS destructors, atomics with memory ordering, threads/mutex/condvars, and C/C++ interop.
- Prove the ELF-to-a.out pipeline on a large multi-section static image with constructor/destructor metadata and measure memory/load behavior.
- Verify remaining `REPORT.md` claims against the pinned Firefox source (static libxul, split_triplet, GTK3, NSS/NSPR static, IPC in-process); keep existing 9front facts evidenced in `PLATFORM_FEASIBILITY.md`.
- Before any Gecko work: implement and test the real NSPR/mozglue/XPCOM prerequisites, pthread-compatible layer, SpiderMonkey platform allocators, networking/NSS, and Plan 9 widget/graphics backend through actual Mozilla source, never through a replacement engine.
