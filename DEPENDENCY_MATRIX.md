# Gecko9 Dependency Matrix

**Date:** 2026-12-27  
**Authority:** `AGENTS.md` §§42–44 and §§5–7  
**Evidence basis:** `REPOSITORY_AUDIT.md`, `PLATFORM_FEASIBILITY.md`, `REPORT.md`, repository files, and host toolchain checks performed 2026-12-27.

## Status and Confidence

- **CONFIRMED:** No Mozilla source tree, `Cargo.lock`, `moz.build`, `moz.configure`, or vendored Firefox dependency source exists in this repository.
- **CONFIRMED:** The only third-party browser-engine code present is under untracked `m3/quickjs/` (QuickJS). It is prohibited as a Firefox substitute by `AGENTS.md` §75 and is not a Gecko9 dependency.
- **OBSERVED (documentation only):** Dependency versions and source paths below that come from `REPORT.md` or milestone test documents are historical claims made against trees that are **not present** in this repository. They are not independently verified here.
- **UNKNOWN:** Exact dependency versions, transitive graph, feature flags, and target requirements for the selected Firefox revision until that revision is imported/pinned and inspected.

## Classification Key

| Label | Meaning in this audit |
| :--- | :--- |
| `COMPATIBLE` | Available and usable for its role, with no known target blocker. |
| `CONFIGURATION_REQUIRED` | Existing code/tool supports the role once build configuration or small settings are supplied. |
| `NATIVE_BACKEND_REQUIRED` | Needs a new Plan 9/9front implementation behind an existing interface. |
| `ADAPTER_REQUIRED` | Needs an explicit compatibility adapter; semantics must be checked. |
| `DEFERRED` | Not needed for the first narrow milestone, but must be documented as unsupported until implemented. |
| `BLOCKED` | Cannot proceed without missing source/tool/capability or an unresolved policy decision. |

## Host and Build Dependencies

| Dependency | Observed/claimed version | Role | Host / target | Native assumptions | Classification | Evidence and notes |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| GCC / G++ | 13.3.0 | Host compiler for early prototypes | Host | Linux x86-64 userland | `COMPATIBLE` (host-only) | Observed on host. Does not prove target runtime. |
| Clang / Clang++ | 18.1.3 | Cross-compiles static x86-64 ELF for milestone builds | Host | Uses custom freestanding headers and `-nostdlib` | `CONFIGURATION_REQUIRED` | Observed. Current Makefiles use Clang/Clang++ plus custom `plan9.ld`; no target libc++/libstdc++. |
| LLD / GNU ld | LLD 18.1.3; GNU ld 2.42 | Static linking | Host | Produces static ELF before a.out conversion | `CONFIGURATION_REQUIRED` | Observed. Large multi-section image not tested. |
| Python | 3.12.3 | Runs `m0/elf2aout.py` | Host | ELF64 x86-64 static only, two PT_LOAD segments | `CONFIGURATION_REQUIRED` | Observed; converter restricts `PT_DYNAMIC`, `PT_INTERP`, `PT_TLS` and segment layout (`m0/elf2aout.py`). |
| GNU Make | 4.3 | Per-milestone builds | Host | No top-level Firefox build harness | `COMPATIBLE` (host-only) | Observed. |
| QEMU | 8.2.2 | Boots 9front test VM, TCG | Host | Serial console test environment; no active display | `CONFIGURATION_REQUIRED` | Observed process PID 18137, 2 vCPU, 2048 MiB; test ISO is repacked `plan9.ini`, not stock byte-for-byte. |
| Rust (`rustc`, `cargo`, `rustup`) | **Absent** | Required by actual Firefox/Gecko (per `REPORT.md` claim) | Host and target | Needs target triple/custom target, `core`/`alloc`/`std`, atomics, TLS, panic strategy | `BLOCKED` | Confirmed absent from PATH and `~/.cargo`/`~/.rustup`. No Rust source or `Cargo.lock` in repo. |
| Plan 9port | Installed at `/usr/local/plan9` | Host experimentation/reference only | Host-only | Not used by project Makefiles | `DEFERRED` (not target) | Confirmed installed; must not be presented as native 9front support. |
| Native 9front compiler tools (`6c`, `6l`, `6a`, `6ar`, `kenc`) | Not found on host | Native target tools | Target-side | kencc ABI incompatible with System V objects | `BLOCKED` for direct native toolchain use | Not on PATH; no target compiler source/toolchain in repo. Cross-toolchain path is the current prototype route. |

## Mozilla Core Components

| Dependency | Observed/claimed version | Purpose | Host / target | Native API assumptions | Classification | Evidence and notes |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Firefox / Gecko source | Claimed `mozilla-firefox/firefox` `878c1c96d8`, 164.0a1 in `REPORT.md`; no source in repo | Browser product and engine | Both | Full Mozilla build system, widgets, graphics, IPC, networking | `BLOCKED` | **CONFIRMED ABSENT** from repository. Revision claim unverified. |
| Gecko (layout, DOM, CSS, painting) | Unknown / absent | HTML/CSS/layout/rendering | Target | Widget toolkit, fonts, graphics, IPC | `BLOCKED` | No source. Do not substitute `m3` DOM/CSS/layout/render. |
| SpiderMonkey | Unknown / absent | JavaScript engine and JIT | Target | `mmap`/`mprotect` replacements, GC aligned pages, executable memory | `BLOCKED` | `m2/TEST_RESULTS.md:68` cites different Firefox commit `76881a5e`; actual source absent. |
| NSPR | Unknown / absent | Threads, sync, files, polling, sockets, process/runtime | Target | pthreads-style layer, `/net`, no `poll`, no user TLS register | `BLOCKED` | `REPORT.md` recommends NSPR pthreads backend plus reader-process poll design; unimplemented. |
| mozglue | Unknown / absent | Low-level runtime, mutexes, allocator, startup support | Target | `pthread_mutex_*`, ELF/static assumptions | `BLOCKED` | No source; `REPORT.md` says static on Linux already, but that is unverified here. |
| XPCOM | Unknown / absent | Components, lifecycle, threading | Target | File abstractions, dynamic/static component registration, thread manager | `BLOCKED` | No source or port. |
| Necko / networking | Unknown / absent | HTTP, DNS, sockets, resource loading | Target | `/net` TCP/UDP, resolver, nonblocking/event layer | `BLOCKED` | No Necko source. `m3/src/net.cc` is custom HTTP without TLS and prohibited. |
| NSS | Unknown / absent | TLS, crypto, certificate validation, root store | Target | Entropy source, static softoken/freebl or PKCS#11 strategy, cert DB storage | `BLOCKED` | No NSS source. `REPORT.md` discusses `MOZ_NSS_STATIC`, `NSS_STATIC_SOFTOKEN`, and cert loading; unverified. |
| IPC layer | Unknown / absent | In-process and multiprocess protocols, shared memory, message pump | Target | No `shm_open`/`mmap`/memfd, no `socketpair`/`SCM_RIGHTS`, no `fork` process model | `BLOCKED` | `REPORT.md` notes IPC must still compile/run in-process even with e10s disabled; new backend required. |
| Firefox frontend / browser UI | Unknown / absent | Actual Firefox application | Target | Native widget/window/input/clipboard/font backend | `BLOCKED` | No source. Custom UI frontends are forbidden. |

## Runtime and Standard Libraries

| Dependency | Observed/claimed version | Purpose | Host / target | Native API assumptions | Classification | Evidence and notes |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| C runtime (libc subset) | Custom `m2b/`/`m2c/`/`m2d/` only | Memory/string, raw file I/O, printf/scanf-like formatting, `/env` | Target | 9front syscalls via custom stubs | `NATIVE_BACKEND_REQUIRED` | Prototype implements small API subset. Not a complete libc. `m2d/native.log` records M2.3 PASS; untracked and not re-run by audit. |
| Math library (`libm`) | Absent | Floating point/transcendentals | Target | Needs libc math implementation | `BLOCKED` | No target libm. |
| C++ standard library (libc++ or libstdc++) | Absent for target | Containers, algorithms, strings, iostreams, atomics, locale | Target | Needs C++ ABI, exceptions/unwinding, TLS, pthreads | `BLOCKED` | Existing C++ builds use `-fno-exceptions -fno-rtti`, freestanding headers, no target stdlib. |
| pthreads layer | Prototype only (`m1src/rt.h`) | Threads, mutexes, condvars, TSD, TLS | Target | `rfork(RFPROC\|RFMEM)`, semaphores, heap stacks, private stack segment, emulated TLS | `NATIVE_BACKEND_REQUIRED` | Prototype limits: 64 KiB stack, 16 TLS keys/4 KiB, no destructors, no timed waits/cancellation, no complete pthread API. `REPORT.md` says real pthreads layer required. |
| C++ exceptions/RTTI/unwinding | Disabled | Mozilla/shared code may use exceptions or require unwind metadata | Target | `.eh_frame` discarded by linker script; no unwinder | `BLOCKED` | `m0/plan9.ld` discards `.eh_frame`; Makefiles disable exceptions/RTTI. |
| TLS | `-femulated-tls` prototype | `thread_local` and runtime TLS | Target | No usable user FS base (`wrfsbase` traps); private stack segment/emutls | `NATIVE_BACKEND_REQUIRED` | Probe evidence in `probes/RESULTS.txt`; implementation has fixed capacity and no destructors. |
| Rust `core`/`alloc`/`std` and crates | Absent | Firefox Rust components (`jsrust`, etc.) | Target | Custom target OS, atomics, TLS, allocator, panic/unwind, C ABI | `BLOCKED` | No Rust toolchain/target; no vendored crates. Classification must be per-crate once source exists. |
| `third_party/rust/libc` (and OS-switching crates) | Unknown / absent | Rust libc bindings | Target | Needs 9front module/target OS support | `BLOCKED` / `ADAPTER_REQUIRED` | `REPORT.md:149` claims no Plan 9 module in vendored libc; unverified without source. |

## Graphics, Text, Media, and Platform Libraries

| Dependency | Observed/claimed version | Purpose | Host / target | Native API assumptions | Classification | Evidence and notes |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Plan 9 `libdraw` / `/dev/draw` | Stock target facility not exercised by committed code | Window creation, drawing, events, clipboard, keyboard/mouse | Target | `/dev/draw/new`, `/dev/mouse`, `/dev/kbd`, `/dev/snarf` as applicable | `NATIVE_BACKEND_REQUIRED` | Active VM has no `/dev/draw`; no widget backend exists. No libdraw usage in committed repo. |
| GTK3 toolkit | Absent / unsuitable | Upstream Unix widget toolkit | Target | Linux/GTK/D-Bus/ATK assumptions | `BLOCKED` / replaced by native backend | `REPORT.md:145` says only Unix toolkit is GTK3 and proposes new `plan9` toolkit from `widget/headless`; unverified. |
| WebRender / Skia / Cairo | Absent | Rendering/compositing | Target | Software path, surfaces, memory, potentially GL/EGL/Vulkan `dlopen` | `BLOCKED` (initial classification) / `UNKNOWN` | No graphics source in repo. `REPORT.md` suggests software WebRender; no build/test evidence. |
| FreeType / HarfBuzz / Fontconfig | Absent | Font loading, shaping, fallback | Target | Font discovery and rasterization on 9front | `BLOCKED` / `DEFERRED` for first milestone | `AGENTS.md` prefers adapting existing Mozilla deps; none present. No font backend exists. |
| ICU / internationalization | Likely transitive Gecko dependency, absent | Unicode, locale, collation | Target | Data files, filesystem layout, threading | `DEFERRED` (early proof of concept) / `BLOCKED` for full Firefox | `REPORT.md` mentions `--without-intl-api` for early SpiderMonkey shell; exact requirement needs source inspection. |
| libffi / js-ctypes | Likely transitive, absent | Native calls from privileged JS | Target | `dlopen` and FFI ABI | `DEFERRED` (planned `--disable-ctypes`) | `REPORT.md:134` proposes disabling; frontend users must be audited against actual source. |
| SQLite | Absent | Profile/storage databases | Target | File locking, journals, POSIX-like file semantics | `BLOCKED` / `DEFERRED` | `REPORT.md` lists sqlite as static library conversion; no source/port. |
| libevent / poll-based event loop | Absent | IPC/event pumps | Target | Stock 9front has no `poll` syscall per `REPORT.md` | `ADAPTER_REQUIRED` | Poll adapter/reader-process design proposed in `REPORT.md`, not implemented. |
| Media stack (FFmpeg/ffvpx, VA-API, WebAudio) | Absent | Audio/video decode and media processes | Target | Runtime loaders, platform audio APIs | `DEFERRED` (initial milestone) | `REPORT.md:131` proposes disabling media decoding initially; must be reported as unsupported, not silently removed. |
| GMP/CDM plugins and third-party PKCS#11 modules | Absent | DRM/media plugins, external security modules | Target | Dynamic loading inherently required | `BLOCKED` / inherently unsupported initially | `REPORT.md:135-136` states these inherently need runtime loading and would be dropped; document consequences. |
| Entropy / RNG source | Not inspected | NSS TLS, crypto, UUIDs | Target | 9front entropy interface must be verified on target | `UNKNOWN` / `NATIVE_BACKEND_REQUIRED` | Not investigated from source in this audit; security-critical, must not be stubbed. |

## Existing Project-Provided Platform Pieces

| Component | Path | Role | Status | Evidence / limitation |
| :--- | :--- | :--- | :--- | :--- |
| ELF-to-a.out converter | `m0/elf2aout.py` | Converts static ELF64 to 9front a.out | `IMPLEMENTED` (prototype) | Restricts to two PT_LOAD segments; rejects dynamic/interp/TLS; no symbols/relocations; not tested at Firefox scale. |
| Linker script | `m0/plan9.ld` | Fixed-address static layout | `IMPLEMENTED` (prototype) | Places `.text`/`.rodata`/`.init_array` in text; discards `.eh_frame`, `.note*`, `.comment`. |
| Startup and syscall stubs | `m0/crt0.s`, `m1src/crt0.s`, `m2c/crt0.s` | Entry, SysV-to-9front syscall bridge, init array walk | `IMPLEMENTED` (prototype) | Saves syscall-clobbered registers; no general runtime startup for Firefox. |
| Threads/TLS/notes runtime | `m1src/rt.h`, `m1src/crt0.s` | rfork threads, mutexes, condvars, emulated TLS, note handling | `IMPLEMENTED` (prototype) | Fixed stack/TLS limits; M1.1/M1.2/M1.3 native evidence mixed prose/conflicting docs. |
| Page allocator | `m2/pages.h` | 1 MiB aligned reservation via `brk`, release via `segfree` | `IMPLEMENTED` (prototype) | 1 GiB budget; no mmap/mprotect; maps conceptually to SpiderMonkey GC allocator per `m2/TEST_RESULTS.md`; not integrated. |
| Minimal libc and argv startup | `m2b/libc.cc`, `m2b/start_args.s` | Strings/memory, file syscalls, argc/argv | `IMPLEMENTED` (prototype) | Documented M2.1 native pass; no raw log in repo; minimal API only. |
| Integrated M2 runtime | `m2c/` | Combines recovered M1 runtime, libc, allocator | `IMPLEMENTED` (prototype) | Documented M2.2 pass; no raw log in repo. |
| Formatted output, errors, `/env` | `m2d/` | `printf` family, error strings, `getenv`/`putenv`, integrated tests | `IMPLEMENTED` (prototype) | `m2d/native.log` untracked records `M2.3 PASS`; README not updated; no `m2d/TEST_RESULTS.md`. |
| Native ABI/kernel probes | `probes/` | Syscall clobber, TLS, segment, JIT, threading, APE probes | `IMPLEMENTED` / historical `TESTED` evidence | `probes/RESULTS.txt` records results; not re-run by audit. |
| VM serial harness | `tools/p9.py` | Sends commands to running QEMU serial socket | `IMPLEMENTED` (test harness) | Hardcodes `/tmp/opencode/gecko9-vm`; outside version control state; repo `qemu.pid` stale. |
| QuickJS-based M3 engine | `m3/` (untracked) | Custom browser-like stack | **PROHIBITED / NOT A DEPENDENCY** | Uses QuickJS instead of SpiderMonkey; custom DOM/CSS/layout/renderer/HTTP; rejects HTTPS; conflicts with `AGENTS.md` §§1, 4, 75. Must not be integrated or treated as progress. Preserve untouched unless user directs otherwise. |

## Immediate Dependency Blockers

- **BLOCKED:** Import and pin the actual Firefox source revision and the matching 9front source/kernel headers for verification.
- **BLOCKED:** Resolve the untracked `m3/` policy conflict without deleting user work: quarantine/separate it or obtain explicit user direction, but exclude it from the Gecko9 build and claims.
- **BLOCKED:** Provide or verify target C++ runtime (libc++, exceptions/RTTI/unwinding, TLS destructors, pthreads) and a Rust target/toolchain before attempting Mozilla components.
- **BLOCKED:** Establish native 9front backend designs/tests for executable memory, filesystem/profile paths, process/IPC, networking (`/net` + no `poll`), NSS entropy/TLS, and graphics/widgets/fonts. No security capability may be weakened to make early tests pass.
- **DEFERRED but documented:** ICU, media, plugins, WebExtensions, and multiprocess isolation are not part of the first proof-of-concept milestone; they must be reported as unsupported rather than silently removed.
