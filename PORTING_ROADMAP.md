# Gecko9 Porting Roadmap

**Date:** 2026-12-27  
**Last revised:** 2026-12-27 (pinned external Firefox/9front source and Rust/9front probe evidence)  
**Target:** native 9front `amd64`  
**Authority:** `AGENTS.md` §§53–64, plus audit evidence in `REPOSITORY_AUDIT.md`, `PLATFORM_FEASIBILITY.md`, and `DEPENDENCY_MATRIX.md`.

## Current Baseline

| Item | Status | Evidence |
| :--- | :--- | :--- |
| Repository audit documents | `OBSERVED` (created and revised 2026-12-27) | `REPOSITORY_AUDIT.md`, `PLATFORM_FEASIBILITY.md`, `DEPENDENCY_MATRIX.md`, `PORTING_ROADMAP.md`, `PORTING_NOTES.md`; committed baseline `0f1431a`, revised with pinned external evidence. |
| Actual Firefox/Gecko source in repo | `CONFIRMED ABSENT` from repo; `CONFIRMED` external checkout | No `moz.build`, `Cargo.toml`, `Cargo.lock`, `third_party/rust`, or Mozilla component directories in repo. Clean pinned checkout at `/home/jxstkxrsty/firefox-878c1c96`, branch `pinned`, HEAD `878c1c96d85577adc5109424749cafb2035bdb83`, version `164.0a1`, 497,981 tracked files. |
| Pinned Firefox revision | `CONFIRMED` external | Matches `REPORT.md` `878c1c96d8`/`164.0a1`; requires Rust `1.95.0` (`Cargo.toml:160`, `python/mozboot/mozboot/util.py:23`); 904 locked packages; 632 `third_party/rust` dirs; zero `plan9`/`9front` refs in `third_party/rust`; `m2/TEST_RESULTS.md`'s `76881a5e` remains inconsistent. |
| 9front target source tree | `CONFIRMED` external | Stock release 11952 source extracted at `/home/jxstkxrsty/9front-source-11952`; verified kernel exec requires `AOUT_MAGIC` a.out (`sysproc.c:391-392`, `dat.h:32`), no `mmap`/`mprotect`/`poll` syscalls (`sys.h`), native `rfork`/rendezvous/semaphores/`nsec`/`/net` libc APIs, APE missing `pthread.h`/`sys/mman.h`/`poll.h`/`sys/epoll.h`/`semaphore.h`/`dlfcn.h`. Not live-tested in this pass. |
| Free-standing amd64 toolchain prototype | `IMPLEMENTED` / partially `TESTED` (documented, not re-run by audit) | `m0/` through `m2d/`; small static ELF→a.out binaries using custom `crt0`, syscall bridge, minimal libc, threads/TLS, page allocator, formatted output. |
| `m2d` M2.3 native run | `OBSERVED` raw log; not independently re-run | `m2d/native.log` (tracked in `0f1431a`) ends `M2.3 PASS`; commit `a255081` message says “untested”; README stops at M2.2. |
| `m3/` earlier custom engine | **PROHIBITED / NON-COMPLIANT**; source currently absent | Initial snapshot had QuickJS + custom DOM/CSS/layout/renderer/HTTP with no TLS, violating `AGENTS.md` §§1, 4, 75. Final check shows only ignored `build/*.o`, `gecko9m3.elf`, empty `evidence/`; source files absent. Do not treat as Gecko9 progress; user decision required. |
| Native graphics environment | `BLOCKED` | Earlier QEMU serial VM had no `/dev/draw`; no QEMU/`p9.py` process was running at final check. |
| Host Rust toolchain | `OBSERVED` (isolated, not global PATH) | Stable `1.101.0 (4fe83d837 2026-12-22)`, nightly `1.103.0-nightly (087137af9 2026-12-26)`, LLVM 23.1.8, `rust-src-1.101.0` under `/home/jxstkxrsty/rust-9front-probe`; zero `plan9`/`9front` entries in both `--print target-list`; explicit `--target x86_64-unknown-plan9` fails. |
| Rust target/`std`/crates | `BLOCKED` (host `core`+`alloc` compiles only) | `rust-src-1.101.0` has no Plan 9 PAL; `libc-0.2.191` has no Plan 9 module; full `std` build fails `unresolved import unistd` at `libc-0.2.191/src/new/mod.rs:290:17`; custom target compiles `core`+`alloc` to ELF64 (`build-core-alloc.log`); 9front loads a.out; no native Rust link/execution. Firefox `rust.configure` requires target in `rustc --print target-list` and target `std` `println!` compile (`rust.configure:308,488,497-581`). |
| Native target test environment | `NOT RUNNING` | No QEMU/`tools/p9.py` process at final check; `/tmp/opencode` ephemeral state may be cleared by restarts. Earlier VM was repacked serial-only ISO. |
| Actual Mozilla build/link/run | `BLOCKED` | No configuration, compilation, link, executable launch, Gecko init, frontend init, content render, or browser validation exists. |

## Sequencing Rules

- **Do not** build or integrate replacement DOM/CSS/layout/rendering/networking/JS engines. Only actual Mozilla source may satisfy milestones.
- Separate host and target roles; never treat Linux host emulation, Plan 9port, or an unverified VM serial command as native target proof.
- Preserve upstream security behavior; do not disable certificate validation, weaken TLS, or fake sandbox/security boundaries.
- Keep changes narrow, attributable, and tested. Do not commit untracked user work or delete `m3/`.
- A milestone is only accepted when its stated acceptance test was executed on the intended target, with commands and raw output recorded.

## Milestone Roadmap

### Milestone 0 — Repository Audit and Source Pinning

**Objective:** Establish a truthful, reproducible baseline and preserve all existing work.

**Current status:** Audit documents updated; Firefox and 9front source revisions are pinned/inspected externally; **not fully accepted** because repository documentation conflicts are unresolved, `m3/` policy disposition is unresolved, and the target environment is not currently provisioned.

**Prerequisites:** None for read-only audit; user direction for any quarantine/move/restore of `m3/`.

**Tasks / acceptance criteria:**
- Record repository state, work tree, toolchain, and active environment. — `OBSERVED` in audit docs.
- Preserve `AGENTS.md`, `m2d/native.log`, `m3/` remnants, archives, and `_.git/` untouched unless explicitly directed. — Maintained; `AGENTS.md` and `m2d/native.log` were committed in `0f1431a`, and `m3/` was not modified by this revision.
- Pin actual Firefox source revision and stock 9front source externally. — **DONE:** `/home/jxstkxrsty/firefox-878c1c96` at `878c1c96d85577adc5109424749cafb2035bdb83` (clean, `164.0a1`); `/home/jxstkxrsty/9front-source-11952` extracted release 11952. Decision on keeping external vs vendoring in repo remains open.
- Reconcile contradictory milestone claims (`README.md`, `m0/TEST_RESULTS.md`, `m1src/TEST_RESULTS.md`, commit `a255081` vs tracked `m2d/native.log`). — Still pending.
- Decide disposition of `m3/` remnants without destroying user work; exclude it from all Gecko9 builds and status claims. — Pending user decision; source currently absent, only ignored build artifacts/empty evidence remain.
- Record whether earlier VM/image was stock or repacked and preserve exact boot/configuration metadata. — Prior audit recorded repacked serial ISO (`plan9.ini` changed) not under version control; no VM running at final check; reproducible provisioning still missing.

**Blockers:** Unresolved `m3/` policy conflict; no reproducible VM provisioning script in repo; no live target VM currently running; documentation conflicts remain.

### Milestone 1 — Target Toolchain Feasibility

**Objective:** Prove or disprove that required native 9front artifacts can be produced and executed, not merely that a trivial C program links.

**Current status:** **PARTIAL / narrow prototype.** Small CLANG/GCC static ELF → a.out programs with custom syscall stubs run on 9front per repository logs/docs. Rust host probes: `core`+`alloc` compile for a custom Plan 9 target to ELF64, but full `std` fails in `libc` (`unresolved import unistd`); no target linked into a.out or executed natively. No full C++ proof.

**Prerequisites:** Milestone 0 source pin and target/toolchain inventory (source pinned externally; target VM currently stopped).

**Tasks / acceptance criteria:**
- Document target a.out format, amd64 ABI, syscall clobbers, TLS model, stack/note behavior, and linker constraints from actual target source and tests. — `AOUT_MAGIC`/`S_MAGIC` loader check and syscall table verified from stock 11952 source; ABI/TLS/note behavior still needs targeted tests.
- Prove native execution on 9front of a meaningful C/C++ test covering:
  - standard containers/algorithms (once target C++ library chosen),
  - heap allocation and `new`/`delete`,
  - static constructors **and destructors**,
  - RTTI and exception throw/catch/unwinding, or document exact blocker and consequences against Firefox requirements,
  - nontrivial `thread_local` with destructors and more than prototype key/arena limits,
  - atomics with required memory orderings,
  - thread creation/join, mutexes, condition variables, timed waits,
  - function pointers/callbacks and C/C++ ABI interoperability.
- Extend/validate ELF-to-a.out conversion for a large multi-section static image: `.init_array`, `.fini_array`, alignment, possible `.eh_frame`/unwind metadata, constructors ordering, large text/data sizes. Measure/record actual behavior or explicit blocker.
- **Rust target proof (blocked):** current host toolchains stable `1.101.0`/nightly `1.103.0-nightly` have no built-in Plan 9 target; `rust-src-1.101.0` has no Plan 9 `std` PAL; `libc 0.2.191` full `std` build fails `unresolved import unistd` at `src/new/mod.rs:290:17`; `core`+`alloc` compile only to ELF64. Must define/implement a target + PAL/libc (or documented no_std strategy), satisfy `rustc --print target-list` and `std` `println!` compile as checked by Firefox `rust.configure:308,488,497-581`, link to an a.out executable, and execute a Rust (and Rust/C interop) test natively on 9front. Record exact commands/logs; if impossible, document exact blocker and consequences.
- Fix stale `qemu.pid`/harness reproducibility and re-provision a documented target VM without disturbing user's work.

**Blockers:** Rust has no built-in Plan 9 target/PAL and `std` fails in `libc`; Rust emits ELF64 objects while 9front loads a.out and `6l` has no ELF support; no Rust compiler/toolchain on stock 9front; no target C++ standard library/unwinder; `elf2aout.py` limitations (`PT_TLS`/dynamic rejected, two PT_LOAD segments); no live VM running; small-image prototypes only.

### Milestone 2 — Required Platform Primitives

**Objective:** Implement and test native 9front facilities required by actual Mozilla callers, with no no-op stubs.

**Current status:** **PARTIAL / prototype only.** `m1src`/`m2*` provide rfork threads, emulated TLS, basic synchronization, minimal libc, raw file syscalls, page allocator, formatted output. Verified stock 11952 source provides native `rfork`/rendezvous/semaphores/`nsec`/`/net` libc APIs but no `mmap`/`mprotect`/`poll` syscalls and lacks APE `pthread.h`/`sys/mman.h`/`poll.h`/`sys/epoll.h`/`semaphore.h`/`dlfcn.h`/`clock_gettime`; Rust `std` Unix PAL assumes the missing POSIX APIs. Gaps remain in complete pthread API/PAL, timers, process control, sockets, polling, filesystem conventions, entropy, and graphics.

**Prerequisites:** Milestone 1 toolchain proof and pinned Mozilla callers.

**Tasks / acceptance criteria:**
- Trace each primitive to actual Mozilla/NSPR/SpiderMonkey/Rust callers.
- Complete pthread-compatible layer over `rfork` + semaphores with heap stacks, correct TLS/TSD semantics, stack-size handling, note/exit group behavior, timed waits, cancellation/cleanup as required.
- Filesystem/profile/cache/download/temp/config path mapping centralized in target layer; directory enumeration, lock/lock-file semantics, error handling, cleanup tested.
- Process launch/wait/exit semantics or explicit blocker; do not assume POSIX `fork`/`exec`/signals.
- Monotonic clock, high-resolution timer, sleep, timed waits, timezone/system info; test that timeouts do not depend on wall clock.
- Polling/event mechanism for NSPR `PR_Poll`/IPC without assuming stock `poll`; prototype reader-process/ring-buffer or verified native equivalent, test cleanup/backpressure.
- `/net` TCP/UDP + DNS mapping, partial I/O, nonblocking/asynchronous behavior, timeouts, error paths, cleanup.
- Memory/executable-memory backend: reserve before first rfork, commit/decommit behavior, segment limits, W^X/security consequences documented, large segment and cross-CPU code-patching tests.
- Entropy/crypto source investigation and secure-memory/certificate storage design; no fake RNG or disabled verification.
- Native 9front graphics/input primitives on a real display environment: window, draw surface, resize/refresh, mouse/keyboard/focus/clipboard/scroll/text input primitives at the backend interface level.

**Blockers:** No Rust target/PAL/std or C++ runtime; no live VM running (earlier VM had no display); stock 9front lacks `mmap`/`mprotect`/`poll` syscalls and APE POSIX headers; no proven user TLS register; limited segment slots and no guard pages; no hardware test for cross-CPU JIT patching.

### Milestone 3 — NSPR, mozglue, and XPCOM

**Objective:** Integrate existing Mozilla low-level infrastructure, not replacements.

**Current status:** **NOT STARTED / BLOCKED** (Mozilla source pinned externally but no Plan 9 target configuration or Rust/C++ toolchain).

**Prerequisites:** Milestones 1–2; Firefox and 9front source pinned; target build configuration beginning.

**Tasks / acceptance criteria:**
- Introduce a genuine Plan 9 target in Firefox's build/configuration architecture, keeping host tools separate from target artifacts; do not alter Linux behavior.
- Compile actual NSPR for target with Plan 9 branches isolated; implement PR_LoadLibrary/static library strategy, file/poll/socket/time/thread integration.
- Compile actual mozglue with target-compatible mutexes/runtime/allocator support and static startup.
- Compile actual XPCOM and initialize/shut down component/thread/event dispatch in controlled native tests.
- Validate contracts with targeted tests: threading, sync, files, networking primitives, component lifecycle, orderly shutdown.
- Document every unsupported area; no silent stubs.

**Blockers:** Rust target/`std`/PAL and C++ runtime gaps; no Plan 9 target configuration; source exists in pinned external checkout but is unmodified/unbuilt for 9front; Firefox `rust.configure` rejects missing target in `rustc --print target-list`.

### Milestone 4 — Gecko Foundation / SpiderMonkey

**Objective:** Build and initialize actual Mozilla engine components for the target.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestone 3 and actual SpiderMonkey source from the pinned checkout (unbuilt for Plan 9).

**Tasks / acceptance criteria:**
- Build actual SpiderMonkey shell `--disable-jit`, `--without-intl-api` (if verified as compatible with selected revision) with `jsrust` static Rust library; run basic upstream tests on target.
- Add real Plan 9 GC aligned-page backend without `mmap` and verified executable-memory backend; enable JIT with `writeProtectCode=false` and documented W^X/security consequence; confirm Ion-compiled hot loop results match interpreter/JIT-off and test cross-CPU patching on hardware.
- Defer Wasm unless/until signal/fault-handler semantics are proven; report as unavailable rather than faking it.
- Build actual Gecko shared/core components needed for a headless render path, keeping upstream code intact; record every downstream patch.
- Validate Gecko initialization, DOM, CSS, layout, script through actual SpiderMonkey, and software rendering to a PNG/headless surface.

**Blockers:** Source pinned externally but no Plan 9 build; Rust target/std missing; executable memory/GC backend; pending static build decisions; ICU/other dependency classifications.

### Milestone 5 — Native Graphics and Widget Backend

**Objective:** Connect actual Firefox widget/graphics architecture to native 9front facilities.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestone 4; graphical 9front test environment with `/dev/draw`.

**Tasks / acceptance criteria:**
- Implement Plan 9 toolkit beginning from actual `widget/headless` architecture as appropriate; integrate `libdraw`/`/dev/draw`, window lifecycle, geometry/resize, surface allocation, damage/refresh, input events, keyboard/mouse/focus/scroll/text input, fonts/Unicode/fallback, clipboard.
- Connect Gecko's actual rendering output/surfaces to native display; software-render first; hardware acceleration deferred unless proven.
- Test window/display/input/render/cleanup and actual Gecko-rendered content. A standalone libdraw demo is not Firefox integration.

**Blockers:** No graphics VM/display; no font stack; widget API details unverified against actual source.

### Milestone 6 — Actual Firefox Startup

**Objective:** Launch the real Firefox application natively with its actual frontend and profile handling.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestones 3–5; static libxul strategy or verified alternative; process/IPC startup design.

**Tasks / acceptance criteria:**
- Produce native target executable containing actual Firefox components; initialize profile, preferences, runtime, XPCOM, Gecko, and actual Firefox frontend; connect native window/input; handle diagnostics and orderly failure/shutdown.
- Drive IPC layer in-process with verified shared-memory/message-pump backends; disable sandbox/multiprocess only as explicitly experimental with consequences documented.
- Record target executable launch, runtime init, Gecko init, frontend init, and resource usage on native 9front.

**Blockers:** Source pinned externally but unbuilt for Plan 9; dynamic/static linking and ELF-to-a.out path unresolved; IPC/shared memory/process launch; actual frontend and GTK replacement; security/sandbox gaps.

### Milestone 7 — First Real Webpage

**Objective:** Load and render real web content through actual Firefox/Gecko stack.

**Current status:** **NOT STARTED**.

**Prerequisites:** Milestone 6.

**Tasks / acceptance criteria:**
- Controlled local fixture/service: URL handling, actual Necko resource loading, HTML parsing, DOM, CSS/layout, Gecko rendering, text/scrolling/navigation, real SpiderMonkey JS execution, images/fonts/resources/errors.
- No hardcoded page contents, screenshots, or substitute engine paths.

### Milestone 8 — Networking and Security

**Objective:** Validate native HTTP/HTTPS, DNS, TLS certificate handling, and security behavior.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestones 2–7; NSS actual integration and entropy verified.

**Tasks / acceptance criteria:**
- Native `/net` DNS/TCP/TLS-capable resource loading, HTTP redirects/partial reads/timeouts/errors/connection closure, real HTTPS with NSS.
- Test valid certificate acceptance and invalid/expired/wrong-host certificate rejection; keep certificate validation intact; verify certificate storage and entropy.
- Document exact security limitations and avoid accidental insecure configurations.

### Milestone 9 — Multiprocess and Isolation

**Objective:** Implement/validate required process, IPC, and isolation architecture or document exact blockers.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestones 2, 6, 8; target process/namespace research against actual 9front source.

**Tasks / acceptance criteria:**
- Map parent/content/socket/GMP/utility process architecture, IPC transports, shared memory, process launch/wait/teardown, failure recovery/crash handling, permissions/isolation.
- Implement and test native mechanisms or document gaps honestly; do not claim Linux sandbox applies or fake isolation.
- Any single-process mode must remain explicitly experimental and separated from production config, with disabled features and security implications documented.

### Milestone 10 — Wider Firefox Functionality

**Objective:** Integrate and validate remaining browser services according to dependency order.

**Current status:** **NOT STARTED / DEFERRED**.

**Prerequisites:** Milestone 7–9 foundation.

**Areas:** images, fonts/Unicode/shaping beyond basic Latin, persistent profiles/preferences, cookies/cache/downloads, clipboard, audio/video/media, accessibility, WebExtensions, DRM/plugins (likely unsupported due to dynamic loading), and other services. Classify each against actual source and target support; do not silently strip features.

### Milestone 11 — Stability and Upstream Maintainability

**Objective:** Make target port reproducible, testable, documented, and maintainable against upstream Firefox.

**Current status:** **NOT STARTED**.

**Prerequisites:** Working progress through at least Milestone 6–7 and meaningful tests.

**Tasks / acceptance criteria:**
- Rebase-friendly isolated platform patches documented in `PORTING_NOTES.md` with rationale/tests/upstreamability.
- Known failures and unsupported functionality documented.
- Repeatable build instructions from pinned revisions to native artifact; automated target tests; resource/stability measurements (memory, threads/processes, startup, page load, cleanup) on specified hardware.
- No claims beyond demonstrated build stages; preserve all honest limitations.

## Smallest Technically Meaningful Next Task

1. **Resolve/impose safety around `m3/`:** keep its remnants untouched; ask the user whether to quarantine/restore/remove the build-artifact residue. Do not commit or integrate it as Gecko9 progress.
2. **Keep Firefox/9front source pinned externally** (verified: `/home/jxstkxrsty/firefox-878c1c96` at `878c1c96d85577adc5109424749cafb2035bdb83`, `164.0a1`; `/home/jxstkxrsty/9front-source-11952`) and decide whether they stay external or are vendored; do not edit Mozilla source yet.
3. **Answer the Rust/9front `std` question with a native executable proof:** design/implement a genuine Plan 9 Rust target and `std` PAL/libc backend (or explicitly document a no_std strategy and why it cannot satisfy Firefox's `rust.configure`/std requirements), establish an object format/link path from Rust ELF64 objects to 9front a.out (or loader-accepted format), link and run a minimal Rust probe (including `std` `println!` if claiming std support) natively on 9front, and record commands/logs. Also re-provision a reproducible QEMU/9front test VM (without disturbing user work) because no VM is currently running.
4. **Reproduce a narrow C++ runtime proof** with the existing a.out toolchain (containers/algorithms, constructors/destructors, exceptions/unwinding, TLS, atomics, threads, C/C++ interop) and resolve contradictory milestone status documents.
5. **Only after the Rust/C++ toolchain and native execution are proven:** implement pinned, tested platform primitives (pthread/TLS/timer/file/IPC-message-pump prerequisites) and build actual NSPR/mozglue/XPCOM/SpiderMonkey from the pinned Mozilla source.

**Immediate blockers preventing larger implementation:** Rust has no built-in Plan 9 target/PAL and `std` fails in `libc`; no a.out-compatible Rust link/native execution path; no Rust compiler on stock 9front; missing full C++ runtime; unresolved `m3/` policy conflict; no live/reproducible target display environment; unverified target interfaces for process/IPC/network/security/graphics. No Gecko porting or replacement-engine work should proceed until these are addressed.
