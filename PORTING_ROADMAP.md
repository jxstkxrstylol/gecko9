# Gecko9 Porting Roadmap

**Date:** 2026-12-27  
**Target:** native 9front `amd64`  
**Authority:** `AGENTS.md` §§53–64, plus audit evidence in `REPOSITORY_AUDIT.md`, `PLATFORM_FEASIBILITY.md`, and `DEPENDENCY_MATRIX.md`.

## Current Baseline

| Item | Status | Evidence |
| :--- | :--- | :--- |
| Repository audit documents | `OBSERVED` (created 2026-12-27) | `REPOSITORY_AUDIT.md`, `PLATFORM_FEASIBILITY.md`, `DEPENDENCY_MATRIX.md`, `PORTING_ROADMAP.md`, `PORTING_NOTES.md`. |
| Actual Firefox/Gecko source in repo | `BLOCKED` | **CONFIRMED ABSENT**; no `moz.build`, `Cargo.toml`, `third_party/rust`, or Mozilla component directories. |
| Pinned Firefox revision | `UNKNOWN` / unverified | `REPORT.md` claims `878c1c96d8` (164.0a1); `m2/TEST_RESULTS.md` cites `76881a5e`; no source or lockfile present. |
| 9front target source tree | `BLOCKED` | Absent from repository; only runtime probe claims in `REPORT.md` and `probes/RESULTS.txt`. |
| Free-standing amd64 toolchain prototype | `IMPLEMENTED` / partially `TESTED` (documented, not re-run by audit) | `m0/` through `m2d/`; small static ELF→a.out binaries using custom `crt0`, syscall bridge, minimal libc, threads/TLS, page allocator, formatted output. |
| `m2d` M2.3 native run | `OBSERVED` raw log; not independently re-run | Untracked `m2d/native.log` ends `M2.3 PASS`; HEAD commit message says “untested”; README stops at M2.2. |
| `m3/` untracked custom engine | **PROHIBITED / NON-COMPLIANT** | QuickJS + custom DOM/CSS/layout/renderer/HTTP; no TLS; violates `AGENTS.md` §§1, 4, 75. Not Gecko9 progress. Preserve untouched; user decision required. |
| Native graphics environment | `BLOCKED` | Active QEMU serial VM reports `/dev/draw` missing; `rio` cannot open display. |
| Host Rust toolchain | `BLOCKED` | No `rustc`, `cargo`, `rustup`, or Rust source in repo. |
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

**Current status:** Audit documents created; **not fully accepted** because source is absent, documentation conflicts are unresolved, and the `m3/` policy conflict needs a user decision.

**Prerequisites:** None for read-only audit; user direction for any quarantine/move of `m3/`.

**Tasks / acceptance criteria:**
- Record repository state, untracked work, toolchain, and active environment. — `OBSERVED` in audit docs.
- Preserve `AGENTS.md`, `m2d/native.log`, `m3/`, archives, and `_.git/` untouched unless explicitly directed.
- Obtain and pin the actual Firefox source revision and matching 9front source/headers in a deliberate, documented location (separate tree, submodule, or archive per user decision). Verify revision IDs from the trees themselves.
- Reconcile contradictory milestone claims (`README.md`, `m0/TEST_RESULTS.md`, `m1src/TEST_RESULTS.md`, commit `a255081` vs untracked native log).
- Decide disposition of untracked replacement stack `m3/` without destroying it; exclude it from all Gecko9 builds and status claims.
- Record whether active VM/image is stock or repacked and preserve exact boot/configuration metadata.

**Blockers:** Missing Firefox/9front source; unresolved `m3/` policy conflict; no reproducible VM provisioning script in repo.

### Milestone 1 — Target Toolchain Feasibility

**Objective:** Prove or disprove that required native 9front artifacts can be produced and executed, not merely that a trivial C program links.

**Current status:** **PARTIAL / narrow prototype.** Small CLANG/GCC static ELF → a.out programs with custom syscall stubs run on 9front per repository logs/docs. No full C++/Rust proof.

**Prerequisites:** Milestone 0 source pin and target/toolchain inventory.

**Tasks / acceptance criteria:**
- Document target a.out format, amd64 ABI, syscall clobbers, TLS model, stack/note behavior, and linker constraints from actual target source and tests.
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
- Assess Rust: install/verify host toolchain, define or prove target triple/standard library support, build and natively run a meaningful Rust library plus Rust/C interop test, and classify crates only from actual Firefox source. If impossible, document exact technical blocker.
- Fix stale `qemu.pid`/harness reproducibility in a documented way without disturbing user's work.

**Blockers:** No Rust toolchain; no target C++ standard library/unwinder; `elf2aout.py` limitations (`PT_TLS`/dynamic rejected, two PT_LOAD segments); small-image prototypes only.

### Milestone 2 — Required Platform Primitives

**Objective:** Implement and test native 9front facilities required by actual Mozilla callers, with no no-op stubs.

**Current status:** **PARTIAL / prototype only.** `m1src`/`m2*` provide rfork threads, emulated TLS, basic synchronization, minimal libc, raw file syscalls, page allocator, formatted output. Gaps remain in complete pthread API, timers, process control, sockets, polling, filesystem conventions, entropy, and graphics.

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

**Blockers:** Source absent; active VM has no display; stock 9front lacks `mmap`/`mprotect`/`poll`/user TLS register; limited segment slots and no guard pages; no hardware test for cross-CPU JIT patching.

### Milestone 3 — NSPR, mozglue, and XPCOM

**Objective:** Integrate existing Mozilla low-level infrastructure, not replacements.

**Current status:** **NOT STARTED / BLOCKED** (no Mozilla source present).

**Prerequisites:** Milestones 1–2; Firefox and 9front source pinned; target build configuration beginning.

**Tasks / acceptance criteria:**
- Introduce a genuine Plan 9 target in Firefox's build/configuration architecture, keeping host tools separate from target artifacts; do not alter Linux behavior.
- Compile actual NSPR for target with Plan 9 branches isolated; implement PR_LoadLibrary/static library strategy, file/poll/socket/time/thread integration.
- Compile actual mozglue with target-compatible mutexes/runtime/allocator support and static startup.
- Compile actual XPCOM and initialize/shut down component/thread/event dispatch in controlled native tests.
- Validate contracts with targeted tests: threading, sync, files, networking primitives, component lifecycle, orderly shutdown.
- Document every unsupported area; no silent stubs.

**Blockers:** Rust/toolchain and C++ runtime gaps; NSPR/mozglue/XPCOM source absent; no Plan 9 target configuration.

### Milestone 4 — Gecko Foundation / SpiderMonkey

**Objective:** Build and initialize actual Mozilla engine components for the target.

**Current status:** **NOT STARTED / BLOCKED**.

**Prerequisites:** Milestone 3 and actual SpiderMonkey source.

**Tasks / acceptance criteria:**
- Build actual SpiderMonkey shell `--disable-jit`, `--without-intl-api` (if verified as compatible with selected revision) with `jsrust` static Rust library; run basic upstream tests on target.
- Add real Plan 9 GC aligned-page backend without `mmap` and verified executable-memory backend; enable JIT with `writeProtectCode=false` and documented W^X/security consequence; confirm Ion-compiled hot loop results match interpreter/JIT-off and test cross-CPU patching on hardware.
- Defer Wasm unless/until signal/fault-handler semantics are proven; report as unavailable rather than faking it.
- Build actual Gecko shared/core components needed for a headless render path, keeping upstream code intact; record every downstream patch.
- Validate Gecko initialization, DOM, CSS, layout, script through actual SpiderMonkey, and software rendering to a PNG/headless surface.

**Blockers:** Missing source; Rust target; executable memory/GC backend; pending static build decisions; ICU/other dependency classifications.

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

**Blockers:** Missing source; dynamic/static linking unresolved; IPC/shared memory/process launch; actual frontend and GTK replacement; security/sandbox gaps.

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

1. **Resolve/impose safety around `m3/`:** keep it untouched; ask the user whether to quarantine it outside the Gecko9 build/tree. Do not commit or integrate it.
2. **Pin the actual Firefox and 9front source revisions** in a deliberate, documented way so API claims in `REPORT.md` can be verified. This unblocks every real porting task.
3. **Reproduce a narrow toolchain/platform proof with recorded commands and raw logs:** correct contradictory milestone status, then extend the existing a.out toolchain proof with a meaningful C++ runtime test and an explicit Rust target feasibility test. Do not edit Mozilla source until the source revision is present and the toolchain test design is grounded in it.
4. **Only after those:** implement pinned, tested platform primitives (starting with pthread/TLS/timer/file/IPC-message-pump prerequisites) and build actual NSPR/mozglue/XPCOM/SpiderMonkey from Mozilla source.

**Immediate blockers preventing larger implementation:** missing Mozilla/9front source; missing Rust and full C++ runtime; unresolved `m3/` policy conflict; no reproducible target display environment; unverified target interfaces for process/IPC/network/security/graphics. No speculative platform or replacement-engine work should proceed until these are addressed.
