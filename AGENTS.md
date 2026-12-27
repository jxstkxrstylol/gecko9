# GECKO9 — MASTER PROJECT DIRECTIVE
## Port the actual Mozilla Firefox browser to native Plan 9 / 9front

**Document type:** Repository-level instructions for coding agents  
**Project:** Gecko9  
**Primary target:** Native 9front, amd64  
**Development hosts:** Linux and other suitable systems, as required  
**Product:** Mozilla Firefox itself, not a replacement browser

This document is the authoritative project directive for agents working in this repository. Read it before inspecting, planning, editing, building, testing, or modifying project files. Preserve existing repository-specific instructions where they do not conflict with this directive. If instructions conflict, explain the conflict and prefer the more specific, technically grounded instruction rather than silently discarding information.

---

# PART I — IDENTITY, PURPOSE, AND NON-NEGOTIABLES

## 1. The actual objective

Gecko9 exists to port the **real Mozilla Firefox browser** to **native Plan 9 / 9front**.

This is an operating-system port of an existing, large, mature software project. It is not a browser-development exercise.

We are not building:

- A new browser.
- A Firefox clone.
- A Firefox-inspired UI.
- A custom HTML renderer.
- A custom DOM implementation.
- A custom JavaScript interpreter.
- A custom CSS engine.
- A browser shell around another browser.
- A Chromium or WebKit wrapper.
- An Electron application.
- A screenshot viewer or remote-browser client.

The existing Mozilla Firefox source code is the product. The engineering task is to make its existing architecture operate correctly on a new native operating-system target: Plan 9 / 9front.

The final target is a native 9front application. Running a Linux Firefox binary through a compatibility environment, running an ordinary Unix build under Plan 9port, or displaying a remote browser session does not satisfy the project objective.

## 2. Target and development environments

Primary target operating system: **9front**.  
Primary target architecture: **amd64**.

Linux Mint or another suitable Unix-like system may be used as a development host, source-management host, build host, or cross-compilation host. Host tools and target tools must be identified separately.

Plan 9port may be used for experiments, compatibility testing, or development assistance. It is not the final target and is not proof of native 9front compatibility.

Always distinguish:

1. Host operating system.
2. Host compiler and host-side build tools.
3. Target architecture.
4. Target ABI and executable format.
5. Cross-compilation toolchain.
6. Target-side libraries and runtime.
7. Native 9front runtime environment.
8. Optional compatibility-test environments.

Do not conflate a successful Linux build with a successful 9front build. Do not conflate a Plan 9port test with native 9front execution.

## 3. Non-negotiable engineering principles

- Preserve Mozilla's existing implementation wherever possible.
- Prefer a narrow platform backend over broad changes to shared code.
- Investigate the checked-out Firefox revision instead of relying on memory.
- Verify APIs, ABI assumptions, and target behavior before using them.
- Preserve upstream security behavior.
- Keep host and target build logic separate.
- Make small, testable changes.
- Record evidence for technical claims.
- Measure resource use rather than guessing.
- Document unavailable functionality honestly.
- Never fabricate test results or claim unexecuted work is complete.
- Never destroy existing user work to simplify an implementation.
- Never silently replace an upstream subsystem with a stub.
- Never call a demonstration or mock-up a Firefox port.

A technically honest blocker is preferable to a fake implementation that appears to work.

## 4. What must be preserved

The port must preserve the actual Mozilla components and architecture, including, as applicable to the selected Firefox revision:

- **Gecko:** HTML processing, DOM, CSS, style resolution, layout, reflow, painting, document lifecycle, and rendering integration.
- **SpiderMonkey:** Mozilla's actual JavaScript engine, runtime, garbage collector, JIT where supportable, and execution semantics.
- **Necko:** Mozilla's actual networking stack and resource-loading architecture.
- **NSS:** Mozilla's cryptographic and TLS infrastructure, including certificate validation.
- **NSPR:** Mozilla's platform/runtime abstraction facilities.
- **XPCOM:** Mozilla's component and runtime infrastructure.
- **mozglue:** Mozilla's low-level runtime and support code.
- **Firefox frontend:** The actual Firefox application and frontend, not a replacement toolbar or test window.
- **Mozilla graphics and widget layers:** Existing rendering and UI architecture adapted to native 9front facilities.
- **Existing image, font, media, accessibility, profile, storage, and browser services** to the extent supported by the target and the chosen release.

Do not replace Gecko, SpiderMonkey, Necko, NSS, the DOM, or the Firefox frontend with custom substitutes. Do not create a second browser engine alongside Firefox.

---

# PART II — REPOSITORY SAFETY AND INITIAL AUDIT

## 5. Mandatory repository audit before implementation

Before editing any implementation file, inspect the actual repository and establish what is present. Do not assume it is an untouched Mozilla checkout or an empty project.

Inspect:

- Repository root and complete directory structure.
- Existing `AGENTS.md` and other project instructions.
- README files and architecture documentation.
- Git branch, remotes, recent history, and working-tree status.
- Tracked modifications and untracked files.
- Submodules and vendored source.
- Firefox source revision, if present.
- Existing downstream patches or forks.
- Existing Plan 9 / 9front experiments.
- Build scripts and configuration.
- Test suites and test fixtures.
- Generated artifacts and local logs.
- Current compiler, linker, Rust, Python, and other host tooling.
- Availability of an actual 9front target or test environment.

Do not run destructive cleanup commands. Do not reset the branch, discard modifications, remove untracked files, overwrite existing instructions, or regenerate a source checkout over local work.

If source is incomplete or absent, report that fact. Do not invent a Firefox revision or pretend source inspection occurred.

## 6. Required audit documents

Create or update the following documents after inspecting the repository. Do not create duplicates if equivalent, current documents already exist; improve those documents instead.

### `REPOSITORY_AUDIT.md`

Record repository purpose, source layout, upstream identity, revision, branch, existing modifications, untracked work, current porting code, build scripts, tests, and verified observations.

### `PLATFORM_FEASIBILITY.md`

Record target architecture, target executable/object format, ABI requirements, compiler and linker feasibility, C++ runtime requirements, Rust feasibility, operating-system interface gaps, graphics feasibility, networking feasibility, and concrete blockers.

### `DEPENDENCY_MATRIX.md`

List major direct and transitive dependencies, exact or observed versions, purpose, host/target roles, native API assumptions, compatibility classification, porting work, and evidence.

### `PORTING_ROADMAP.md`

Describe sequenced milestones, prerequisites, dependencies between tasks, acceptance criteria, known blockers, and current status.

### `PORTING_NOTES.md`

Track downstream changes by source path, reason, relevant Mozilla abstraction, intended semantics, tests, limitations, upstream equivalent, and potential upstreamability.

Every report must distinguish verified facts from assumptions. Use explicit labels such as `CONFIRMED`, `OBSERVED`, `LIKELY`, `UNKNOWN`, `BLOCKED`, `IMPLEMENTED`, `BUILT`, and `TESTED`.

## 7. Evidence requirements

A source file existing does not prove that its implementation works on Plan 9. A build configuration accepting an operating-system name does not prove runtime support. A successful link does not prove that an executable starts. A program opening a window does not prove Gecko or Firefox is initialized.

For every important claim, record the source path, command, test, or primary documentation that supports it. If verification was not possible, say so.

Never claim that a test passed unless it was actually executed successfully. Never invent logs, benchmark values, build results, or platform capabilities.

---

# PART III — FIREFOX SOURCE AND PLATFORM ARCHITECTURE

## 8. Inspect the exact Mozilla revision

Firefox internals, build definitions, dependencies, and platform interfaces change over time. Inspect the exact source revision used by this repository. Do not assume that directory names, APIs, or platform support from an older release remain valid.

Determine:

- Upstream repository and canonical source.
- Exact commit, tag, or release.
- Local branch and downstream patches.
- Submodule revisions.
- Dependency lockfiles and vendored components.
- Relevant upstream platform backends.
- Build-system generation and configuration conventions.

Use the checked-out source as the authority for file paths and API signatures.

## 9. Areas to investigate

The following paths are investigation starting points only. Confirm their existence and relevance in the selected revision before relying on them:

- `xpcom/`
- `mozglue/`
- `nsprpub/`
- `widget/`
- `gfx/`
- `toolkit/`
- `ipc/`
- `security/`
- `netwerk/`
- `dom/`
- `js/`
- `media/`
- `image/`
- `layout/`
- `browser/`
- `build/`
- `third_party/rust/`

Study how existing platforms divide shared code from operating-system-specific implementations. Examine Linux, Windows, macOS, and relevant BSD implementations where they provide useful architectural examples. Do not copy one platform backend blindly: understand the interface contracts and the target semantics first.

## 10. Build a platform-dependency map

For each relevant subsystem, identify:

1. Public or internal interface used by callers.
2. Existing implementations on supported platforms.
3. Direct operating-system calls or library dependencies.
4. Expected semantics, including error behavior.
5. Initialization and shutdown requirements.
6. Threading and ownership assumptions.
7. Whether existing shared code is already portable.
8. What must be provided by a Plan 9 backend.
9. How the new behavior can be tested.

Do not modify directories simply because they appear in this document. Only change code when source inspection identifies a real requirement.

---

# PART IV — TOOLCHAIN, ABI, C++, AND RUST

## 11. Toolchain feasibility is a foundational milestone

Firefox is a large C, C++, Rust, assembly, and generated-code project. It depends on substantial compiler, linker, standard-library, runtime, and build-tool functionality.

Do not assume the native Plan 9 compiler can compile current Firefox. Do not assume the Linux compiler's output is a native Plan 9 executable. Do not assume that a Rust crate compiling on Linux proves it is usable on 9front. Do not assume that Plan 9port resolves ABI or runtime incompatibilities.

Establish whether a suitable native or cross-compilation toolchain can produce executables accepted by the native 9front runtime.

## 12. C and C++ compiler investigation

Inspect and test:

- Required C language versions and compiler features.
- Required C++ language standard for the selected Firefox revision.
- Templates and compiler intrinsics.
- Standard library availability and completeness.
- C++ ABI and name mangling.
- Calling conventions and structure layout.
- Exceptions and stack unwinding.
- RTTI.
- Static and dynamic initialization.
- Global constructors and destructors.
- Heap allocation and deallocation.
- Thread support and thread-local storage.
- Atomic operations and memory ordering.
- Compiler builtins.
- Inline and external assembly.
- Debug information and symbol handling.
- Link-time optimization assumptions, if used.

Do not infer full C++ runtime support from a trivial C++ compilation. Test the language and runtime features actually required by dependencies.

## 13. Linker, object format, and executable investigation

Document:

- Target object format.
- Target executable format.
- Relocation types.
- Symbol format and resolution.
- Static-linking support.
- Dynamic-linking model, if any.
- Shared-library behavior, if any.
- TLS relocations and runtime support.
- Exception metadata and unwinding.
- Linker scripts and startup objects.
- Program entry and runtime initialization.
- Loader behavior.
- Required target-side runtime libraries.

Do not casually assume ELF, Linux dynamic linking, or the Linux amd64 ABI is available natively. Verify what the target compiler emits and what the native loader accepts.

If a compatibility layer, translation layer, or different linking strategy is proposed, document its scope, limitations, maintenance cost, security implications, and whether it still produces a genuinely native target application.

## 14. Rust investigation

Inspect the Rust requirements of the selected Firefox revision and all relevant crates. Determine:

- Whether a target triple exists or a custom target is necessary.
- Whether `core`, `alloc`, and `std` can be built for the target.
- Allocator requirements.
- Threading and synchronization assumptions.
- Atomic instruction and memory-ordering requirements.
- Panic strategy and unwinding requirements.
- TLS requirements.
- C ABI interoperability.
- Build-script host/target behavior.
- Native library dependencies.
- Dynamic-library assumptions.
- Unsupported crate functionality.

Classify dependencies individually. Some pure Rust code may be portable while platform-facing crates may not be. Do not label all Rust code either compatible or incompatible without evidence.

## 15. Host tools versus target tools

For each tool, identify whether it runs on the host or target. Keep host Python, code generators, bindgen, packaging tools, compilers, and build helpers distinct from target compilers, target libraries, and the final runtime.

Never link Linux host libraries into a native 9front executable by accident. Never treat a host-side test as proof of target behavior.

## 16. Toolchain proof tests

Before attempting a full Firefox build, create small, reproducible tests using the intended target toolchain. Test, as applicable:

- C compilation and native execution.
- C++ compilation and native execution.
- Required standard-library containers and algorithms.
- Heap allocation.
- Static initialization.
- Exceptions and unwinding.
- RTTI.
- TLS.
- Atomics.
- Thread creation and synchronization.
- Function pointers and callbacks.
- C/C++ ABI interoperability.
- Rust library compilation and linking.
- Rust/C interoperability.
- Object linking and native executable generation.
- Runtime startup and shutdown.

A Linux-only test does not satisfy a native 9front test. Record exact commands, artifacts, target environment, and output.

---

# PART V — PLAN 9 / 9FRONT OPERATING-SYSTEM INTEGRATION

## 17. Study the actual target

Use the actual selected 9front revision, headers, libraries, manuals, source, and working native programs as primary evidence. Do not assume that Plan 9 from Bell Labs, 9front, and Plan 9port expose identical interfaces or semantics.

Record differences explicitly. Verify the exact facilities available on the target rather than relying on familiarity with another Unix-like system.

## 18. Filesystem and namespace integration

Firefox assumes filesystem behaviors that may not map directly to Plan 9. Investigate:

- Open, create, read, write, seek, close, rename, and remove operations.
- Directory enumeration and metadata.
- File permissions and ownership.
- File locking and lock files.
- Temporary files and temporary directories.
- User configuration and profile storage.
- Cache and download locations.
- File change notification.
- Memory-mapped files, if required.
- Namespace and mount behavior.
- Device and service files.

Design a deliberate native mapping for Firefox profiles, cache, downloads, configuration, and temporary data. Centralize platform-specific path decisions. Do not scatter assumed Unix paths throughout shared Mozilla code.

## 19. Process management

Investigate native process creation, execution, waiting, termination, exit status, argument passing, environment setup, working-directory behavior, process namespaces, resource limits, and cleanup.

Map the semantics Firefox actually needs. Do not assume `fork`, `exec`, Unix signals, or conventional process inheritance exists with identical behavior. Do not implement fake process functions that merely return success.

## 20. Threads and synchronization

Investigate the native threading model and exact semantics for:

- Thread creation, exit, join, and cleanup.
- Thread-local storage.
- Mutexes.
- Condition variables.
- Semaphores or equivalent primitives.
- Atomic operations and memory ordering.
- Timed waits.
- Timers and sleep.
- Cancellation and shutdown.
- Thread naming and priorities, if needed.
- Interaction with UI and event dispatch.

Reuse NSPR abstractions where appropriate, but implement missing native behavior according to the real API contract. Test concurrency separately. Never emulate synchronization with no-op stubs.

## 21. Memory and virtual-memory behavior

Investigate heap allocation, page allocation, virtual memory, mapping, protection changes, shared memory, executable memory, alignment, address-space assumptions, memory limits, and garbage-collector requirements.

SpiderMonkey and graphics code may rely on memory behavior that differs from native Plan 9. Identify exact requirements, especially JIT executable-memory behavior and garbage collection. Do not silently weaken memory protection or pretend an unsupported facility is available. If a capability is absent, document the consequences and investigate a safe alternative.

## 22. Time and system information

Distinguish wall-clock time from monotonic time. Investigate high-resolution clocks, timers, timed waits, sleep, time conversion, time zones, CPU detection, memory information, and system capability queries.

Timeouts and duration measurement must use an appropriate monotonic source where available. Do not use a clock that can jump as a substitute without explaining the risk.

## 23. Environment and user services

Investigate environment variables, user identity, home/profile conventions, locale, language, timezone, configuration, service discovery, and temporary storage. Map Firefox requirements to native facilities. Do not assume Linux directory conventions or environment behavior are present unchanged.

## 24. Dynamic libraries and runtime loading

Determine whether the native target supports the dynamic-loading behavior Firefox requires. Investigate module discovery, symbol resolution, initialization, unloading, ABI compatibility, and runtime loader behavior.

Do not claim dynamic loading works without a native test. If the initial port requires a different strategy, document its limitations and every affected Mozilla subsystem. Do not hide this architectural decision.

---

# PART VI — MOZILLA LOW-LEVEL LAYERS

## 25. NSPR port

Inspect the selected NSPR revision and identify the actual platform-dependent implementations needed by Firefox. Investigate threading, synchronization, file operations, networking, process management, memory, timers, runtime initialization, dynamic loading, and system information.

Reuse portable implementations wherever their semantics fit. Implement only required platform gaps. Preserve public and internal API contracts. Build and test components independently before integrating them into Firefox.

## 26. mozglue

Inspect mozglue responsibilities in the checked-out revision. Determine platform dependencies related to allocation, runtime startup, symbol resolution, executable loading, threading, crash handling, dynamic linking, and system services.

Prefer dedicated target code over global modifications. Do not change shared behavior merely to get past one compile error.

## 27. XPCOM

Investigate XPCOM initialization, component registration, component loading, reference ownership, thread requirements, event dispatch, file abstractions, and orderly shutdown.

Successful compilation is not proof of correct XPCOM initialization. Validate actual runtime behavior and record missing capabilities.

## 28. IPC

Study Firefox's actual IPC architecture. Investigate transports, serialization, process launch, shared-memory transport, synchronization, event dispatch, failure recovery, resource ownership, and shutdown.

Determine which facilities can be implemented with native 9front mechanisms and which need a compatibility layer. Do not assume Unix domain sockets, POSIX shared memory, `eventfd`, `epoll`, or conventional Unix process primitives exist. Use actual target facilities and preserve message and failure semantics.

---

# PART VII — GRAPHICS, WIDGETS, AND INPUT

## 29. Preserve Firefox rendering

The purpose of graphics work is to connect Firefox's existing rendering and widget architecture to native 9front facilities. It is not to write a new renderer.

Inspect the actual rendering pipeline and classify the dependencies that matter in the chosen revision. Investigate Gecko painting, WebRender, Skia, Cairo, FreeType, Fontconfig, HarfBuzz, compositing, image surfaces, shared-memory buffers, and GPU integration where present.

For each component, classify it as:

- Already portable and verified.
- Needs build configuration.
- Needs a native backend.
- Needs a compatibility adapter.
- Can be deferred without blocking the current milestone.
- Blocked by a missing target capability.

Do not claim that a graphics library is supported merely because its source compiles.

## 30. Native 9front window backend

Investigate libdraw and the actual 9front window/display environment. Study Firefox's widget interfaces before writing a backend.

The eventual native backend must integrate with the real Firefox application and support, as required by the chosen architecture:

- Window creation and destruction.
- Window resizing and screen geometry.
- Drawing surfaces and refresh handling.
- Input event delivery.
- Keyboard and mouse interaction.
- Focus and activation.
- Scrolling.
- Text input.
- Font integration.
- Clipboard operations where available.
- Correct cleanup and error handling.

A standalone libdraw test window is useful for validating native primitives, but it is not Firefox integration and must not be reported as such. Do not replace the actual Firefox frontend with a hardcoded demo UI.

## 31. Text, Unicode, and fonts

Investigate font discovery, font enumeration, loading, fallback, metrics, glyph rasterization, Unicode handling, text shaping, bidirectional text, line breaking, and cache behavior.

Prefer adapting existing Mozilla dependencies such as FreeType and HarfBuzz where feasible. Avoid inventing a new font engine without a demonstrated need. Document unsupported scripts, shaping behavior, or fallback limitations.

## 32. Software rendering and GPU support

Determine whether Firefox's existing rendering stack can use a software-rendering configuration on the target. Investigate pixel formats, allocation, buffer transfer, compositing, damage tracking, refresh, and performance.

GPU acceleration may be deferred if no suitable native interface exists, but Gecko's actual rendering output must remain the source of page rendering. Do not claim WebRender or hardware acceleration works without end-to-end evidence.

## 33. Input and event dispatch

Map native keyboard, mouse, pointer, wheel, focus, and window events to Firefox's widget/event abstractions. Validate key press/release, character input, modifiers, pointer movement, mouse buttons, scrolling, focus transitions, resize, and cleanup.

Do not bypass Firefox event dispatch with hardcoded page-specific interactions.

---

# PART VIII — NETWORKING AND SECURITY

## 34. Necko integration

Preserve Firefox's Necko networking architecture. Inspect the exact way it depends on NSPR and platform socket/DNS facilities. Implement only the native integration required by the target. Do not build a second browser networking stack or replace Necko with command-line tools.

## 35. Native networking investigation

Inspect the actual 9front networking interfaces and semantics. Determine support and limitations for:

- DNS lookup.
- TCP connections.
- Connection lifecycle.
- Partial reads and writes.
- Nonblocking I/O or equivalent asynchronous behavior.
- Timeouts.
- IPv4.
- IPv6, if available.
- Error reporting.
- Resource cleanup.

Do not invent a POSIX socket implementation and assume the target provides it. Document the exact mapping from Necko/NSPR requirements to native target facilities.

## 36. HTTP and HTTPS

Validate real HTTP behavior, including response parsing, headers, bodies, partial reads, redirects, timeouts, connection failures, and orderly closure. Preserve Mozilla's existing protocol implementation.

HTTPS must use real TLS and certificate validation. Preserve NSS. Never disable certificate validation, accept invalid certificates silently, or weaken cryptographic behavior merely to make a test page load.

## 37. NSS, entropy, and certificate storage

Investigate target entropy sources, cryptographic dependencies, random-number requirements, certificate database behavior, trust configuration, TLS initialization, key handling, and secure-memory assumptions.

Use supported native facilities and Mozilla's existing security architecture. Record any missing capability as a blocker. Security behavior must not be faked.

## 38. Profiles, cookies, cache, and downloads

Investigate Firefox's actual storage systems and filesystem assumptions for profiles, preferences, cookies, cache, downloads, local storage, session data, and locks. Preserve existing Firefox implementations and provide a deliberate native location and lifecycle design.

---

# PART IX — MULTIPROCESS ARCHITECTURE AND ISOLATION

## 39. Multiprocess Firefox

Firefox is not merely a single window that renders pages. Its process architecture is a significant part of the product and security model.

Inspect the actual chosen revision and map:

- Browser/parent process.
- Content processes.
- IPC transports.
- Process startup and teardown.
- Shared memory.
- Resource sharing.
- Failure recovery.
- Crash handling.
- Process permissions and isolation.

Identify exactly which facilities are unavailable or semantically different on 9front.

## 40. Temporary single-process experiments

A restricted single-process experiment may be useful to isolate early Gecko, widget, or rendering integration. It must be explicitly experimental, documented, separated from production configuration, and accompanied by a description of disabled functionality and security implications.

Do not silently remove multiprocess support. Do not describe a single-process or insecure configuration as a completed or production-ready Firefox port.

## 41. Sandbox and security boundaries

Investigate Firefox's process sandbox assumptions and determine what native 9front mechanisms can provide. Consider namespace restrictions, filesystem access, process isolation, network access, IPC authorization, memory isolation, device access, and resource limits.

Do not claim that a Linux sandbox applies to 9front. Do not invent a fake sandbox. Document precise security gaps and do not hide them from users or from project status reports.

---

# PART X — DEPENDENCIES AND BUILD SYSTEM

## 42. Dependency inventory

For every important dependency record:

- Name and observed version.
- Source and license.
- Purpose in Firefox.
- Host-side requirements.
- Target-side requirements.
- Compiler and ABI requirements.
- Runtime and native API assumptions.
- Availability on 9front.
- Porting work required.
- Current status and evidence.
- Known limitations.

Classify each dependency as `COMPATIBLE`, `CONFIGURATION_REQUIRED`, `NATIVE_BACKEND_REQUIRED`, `ADAPTER_REQUIRED`, `DEFERRED`, or `BLOCKED`. Do not classify an entire language or ecosystem from one example.

Do not remove or replace dependencies without understanding their purpose and consequences.

## 43. Mozilla build integration

Inspect the selected revision's actual build system. Relevant starting points may include `moz.build`, `moz.configure`, configure logic, OS detection, compiler and linker configuration, toolchain definitions, Rust target configuration, feature detection, generated headers, dependency setup, and packaging.

Introduce a genuine Plan 9 target through the project's established configuration architecture. Avoid scattered hardcoded flags and avoid altering Linux behavior to make the new target appear to work.

Keep host tools, target compilers, target libraries, generated files, and final artifacts separated and reproducible.

## 44. Feature detection

Do not assume the availability of POSIX, pthreads, `mmap`, `dlopen`, ELF, Unix-domain sockets, `epoll`, `eventfd`, conventional shared memory, conventional signals, or GNU-specific compiler features.

Some may have native equivalents; some may need adapters; others may be unavailable. Verify each one. Configuration must not advertise a capability that the runtime does not actually provide.

## 45. Build status vocabulary

Report these as separate states:

1. Configuration completed.
2. Source compilation completed.
3. Linking completed.
4. Target executable generated.
5. Native target executable launched.
6. Required runtime initialized.
7. Gecko initialized.
8. Firefox frontend initialized.
9. Real content rendered.
10. Browser behavior validated.

Do not use the word `working` without identifying which of these stages has actually been demonstrated.

---

# PART XI — TESTING AND VALIDATION

## 46. General testing rules

Every meaningful platform implementation requires tests. A test must verify actual behavior rather than merely return success.

Never delete a failing test to obtain a green result. Never weaken a test without explaining the technical reason. Never claim a test passed if it was not executed. Record exact commands, environment, target, output, and known limitations.

Use upstream Mozilla tests where applicable, supplemented by focused native Plan 9 tests. A test that runs on Linux may validate shared logic but does not by itself validate native target integration.

## 47. Toolchain tests

Validate target compilation, C++ runtime behavior, ABI, object generation, linking, exception handling, TLS, atomics, threads, Rust interoperability, startup, and native execution as required by the selected source revision.

## 48. Operating-system tests

Validate filesystem operations, directory behavior, process launch and wait, environment handling, threads, synchronization, timers, memory behavior, network operations, error paths, and cleanup.

## 49. Mozilla component tests

As integration progresses, validate NSPR, mozglue, XPCOM, SpiderMonkey, NSS, Necko, Gecko initialization, DOM, layout, graphics, and widget behavior. Use real Mozilla source and relevant upstream tests wherever possible. Explain tests that cannot run and why.

## 50. Graphics tests

Validate native window creation, drawing, resizing, refresh, fonts, Unicode, input, scrolling, surface allocation, event routing, resource cleanup, and finally actual Gecko-rendered content. A hand-drawn demo is only a primitive/backend test.

## 51. Browser end-to-end tests

Eventually validate actual Firefox startup, profile initialization, real frontend initialization, URL navigation, HTML, DOM, CSS, JavaScript through SpiderMonkey, HTTP, HTTPS, certificate rejection, images, fonts, resources, errors, and orderly shutdown.

Use controlled local fixtures and local test services where possible so tests are repeatable. Do not rely exclusively on external websites.

## 52. Resource and stability tests

Measure memory use, process count, thread count, startup time, page-loading time, disk/cache use, rendering performance, cleanup, and behavior under resource pressure. Record hardware and environment. Do not invent performance values or optimize based on guesses.

---

# PART XII — DEVELOPMENT MILESTONES AND ACCEPTANCE CRITERIA

## 53. MILESTONE 0 — REPOSITORY AUDIT

**Objective:** Understand the actual project and preserve existing work.

Deliverables: current audit documents, verified source revision, working-tree inventory, toolchain inventory, and evidence-based feasibility report.

Acceptance criteria:

- Repository and source state documented.
- Existing changes and untracked files preserved.
- Firefox revision identified where available.
- Host and target distinguished.
- Main architectural and toolchain blockers identified.
- No destructive cleanup performed.

## 54. MILESTONE 1 — TARGET TOOLCHAIN FEASIBILITY

**Objective:** Prove or disprove that the required native target artifacts can be produced.

Acceptance criteria:

- Target architecture and ABI documented.
- Compiler, linker, object format, executable format, and runtime identified.
- Required C++ language/runtime features tested.
- Rust feasibility assessed with evidence.
- Native executable generation and execution demonstrated for meaningful tests, or precise blockers documented.

Do not claim completion because a trivial C file compiles.

## 55. MILESTONE 2 — REQUIRED PLATFORM PRIMITIVES

**Objective:** Implement and test the specific native facilities required by Firefox.

Acceptance criteria:

- Requirements traced to actual Mozilla callers.
- Native API behavior verified.
- Missing interfaces implemented or explicitly blocked.
- Error handling and cleanup tested.
- No fake no-op compatibility functions.

## 56. MILESTONE 3 — NSPR, MOZGLUE, AND XPCOM

**Objective:** Integrate the existing Mozilla low-level infrastructure.

Acceptance criteria:

- Relevant components compile for the target configuration.
- Runtime behavior is tested where possible.
- Platform-specific changes are isolated.
- Existing APIs and contracts are preserved.
- Unsupported areas are accurately documented.

## 57. MILESTONE 4 — GECKO FOUNDATION

**Objective:** Build and initialize actual Gecko components.

Acceptance criteria:

- Actual Mozilla source is used.
- Required dependencies are accounted for.
- Gecko components initialize where supported.
- No replacement rendering engine is present.
- Relevant tests run or are documented as blocked.

## 58. MILESTONE 5 — NATIVE GRAPHICS AND WIDGET BACKEND

**Objective:** Connect Firefox's real widget and graphics architecture to native 9front facilities.

Acceptance criteria:

- Native window integration exists.
- Actual Firefox widget interfaces are used.
- Rendering surfaces are connected.
- Input events are delivered through the proper architecture.
- Real Gecko output can be displayed.

A standalone libdraw window does not complete this milestone.

## 59. MILESTONE 6 — ACTUAL FIREFOX STARTUP

**Objective:** Launch the real Firefox application natively.

Acceptance criteria:

- Native target executable.
- Successful process startup.
- Mozilla runtime initialization.
- Firefox frontend initialization.
- Profile handling.
- Native window integration.
- Useful diagnostics and orderly failure handling.

A test application that initializes one Gecko library is not the Firefox application.

## 60. MILESTONE 7 — FIRST REAL WEBPAGE

**Objective:** Load and render real content using Firefox's existing stack.

Acceptance criteria:

- URL handling.
- Necko resource loading.
- HTML processing.
- DOM construction.
- CSS and layout.
- Gecko rendering.
- Text and scrolling.
- Navigation.
- JavaScript via SpiderMonkey where supported.

Do not hardcode page contents or substitute screenshots.

## 61. MILESTONE 8 — NETWORKING AND SECURITY

**Objective:** Validate native networking, HTTPS, and security behavior.

Acceptance criteria:

- HTTP and HTTPS behavior.
- DNS and connection handling.
- Valid certificate acceptance.
- Invalid certificate rejection.
- Redirect and network error handling.
- No accidental insecure configuration.

## 62. MILESTONE 9 — MULTIPROCESS AND ISOLATION

**Objective:** Implement and validate the required process and IPC model.

Acceptance criteria:

- Process architecture mapped.
- IPC requirements implemented or explicitly blocked.
- Security limitations documented.
- Actual process behavior tested.
- No misleading production-readiness claims.

## 63. MILESTONE 10 — WIDER FIREFOX FUNCTIONALITY

**Objective:** Integrate and validate additional functionality according to dependency order.

Areas include images, fonts, persistent profiles, preferences, cookies, cache, downloads, clipboard, audio, video, media, accessibility, and other browser services. Prioritize based on actual dependencies and target support.

## 64. MILESTONE 11 — STABILITY AND UPSTREAM MAINTAINABILITY

**Objective:** Make the port testable, stable, documented, and maintainable against upstream Firefox.

Acceptance criteria:

- Known failures documented.
- Resource cleanup validated.
- Tests repeatable.
- Build instructions reproducible.
- Downstream patches tracked.
- Platform changes isolated.
- Upstream rebasing remains manageable.
- Unsupported features clearly described.

---

# PART XIII — CODING AGENT WORKFLOW

## 65. Before every implementation task

Before editing a subsystem:

1. Read this file and any more-specific directory instructions.
2. Inspect the exact source files and their callers.
3. Inspect related platform implementations.
4. Read relevant tests.
5. Identify the interface contract and expected semantics.
6. Identify platform assumptions.
7. Understand memory ownership and resource lifecycle.
8. Understand initialization and shutdown behavior.
9. Identify affected dependencies.
10. Define the smallest technically meaningful change.
11. Define how it will be tested on host and target.

Do not edit a component based only on its directory name or an assumed architecture.

## 66. Implementation quality

Code must match surrounding Mozilla conventions and preserve API contracts. Handle partial I/O, error paths, allocation failures, initialization failures, and shutdown. Keep ownership clear. Avoid unnecessary global state, duplicated abstractions, and speculative frameworks.

Prefer a small working implementation with real tests over a large unverified rewrite. Do not create placeholder functions that misrepresent missing platform behavior.

## 67. Build and test after changes

After each meaningful change:

- Build the narrowest affected target first.
- Run relevant unit or integration tests.
- Run target-side tests when possible.
- Inspect warnings and failures.
- Check for unrelated-platform regressions.
- Record actual commands and results.
- Update documentation and status.

Do not suppress errors or warnings just to make output look clean. If a known toolchain limitation requires a temporary workaround, document it and keep it scoped.

## 68. Git safety

Before editing, inspect `git status`. Preserve all tracked changes and untracked files. Never run `git reset --hard`, `git clean`, broad deletion commands, or other destructive cleanup unless the user explicitly requests it and the affected data is understood.

Do not force-push, rewrite history, or automatically commit/push without explicit instruction. Do not modify unrelated files. Do not overwrite existing `AGENTS.md` files without first preserving and reviewing them.

## 69. Dependency changes

Before adding a dependency, explain its purpose, license, host and target requirements, native compatibility, maintenance cost, and whether Mozilla already supplies equivalent functionality. Verify its target support. Do not introduce closed-source runtime dependencies without explicit project approval.

## 70. Agent progress reports

Progress reports must state:

- What was inspected.
- What was changed.
- Why it was changed.
- What was built.
- Which tests were actually executed.
- Actual results.
- Known limitations.
- Remaining blockers.
- The next logical task.

Do not inflate progress. Do not describe generated files as completed functionality. Do not say "Firefox works" when only a component or demonstration runs.

---

# PART XIV — PERFORMANCE, RELIABILITY, AND MAINTAINABILITY

## 71. Performance approach

Firefox is a substantial application. Do not assume desktop-platform defaults will be appropriate for 9front, but do not strip core features prematurely to produce a smaller artifact.

First establish the real porting path. Then measure memory, process and thread count, startup time, page-loading time, cache use, rendering cost, disk use, and cleanup. Optimize based on evidence.

## 72. Resource management

Investigate heap growth, fragmentation, memory mapping, rendering surfaces, image decoding, font caches, IPC buffers, process count, thread count, and cache storage. Any limits must be based on actual target constraints and documented. Do not add arbitrary limits that silently break expected Firefox behavior.

## 73. Failure behavior

Handle missing dependencies, initialization failures, allocation failures, invalid resources, network failures, rendering failures, missing fonts, child-process failures, and shutdown errors. Nonessential feature failures should not cause arbitrary crashes. Security and correctness failures must not be silently ignored.

## 74. Upstream compatibility

Keep downstream changes narrow and attributable. Record every meaningful patch, its reason, the relevant Mozilla abstraction, its tests, and whether it might be suitable for upstreaming. Avoid unnecessary divergence and keep future rebases practical.

---

# PART XV — FORBIDDEN SHORTCUTS

## 75. Never do any of the following

- Build a replacement browser and call it Firefox.
- Replace Gecko, SpiderMonkey, Necko, NSS, XPCOM, or the Firefox frontend with mocks.
- Replace real rendering with hand-drawn HTML or screenshots.
- Fake JavaScript execution.
- Fake TLS or certificate verification.
- Disable certificate verification to make websites load.
- Silently remove process isolation or security checks.
- Pretend a Linux executable is a native 9front executable.
- Present Plan 9port execution as proof of native 9front support.
- Claim an empty window demonstrates Firefox integration.
- Claim an executable works without running it on the intended target.
- Invent APIs or ABI behavior.
- Assume POSIX facilities exist without checking.
- Assume Rust or modern C++ support without testing.
- Delete user work, logs, or untracked files to simplify the repository.
- Overwrite source or instructions without reviewing existing contents.
- Remove failing tests to obtain a green build.
- Hide compiler errors or fabricate benchmark results.
- Generate large amounts of untested code for appearances.
- Create empty modules for speculative future architecture.

When something is unavailable, identify the exact dependency and investigate alternatives. When an implementation is blocked, document the blocker and its consequences. Do not make an unsupported claim that it is solved.

---

# PART XVI — DEFINITION OF SUCCESS

## 76. Final acceptance criteria

A completed Gecko9 port must:

1. Use actual Mozilla Firefox source.
2. Produce native 9front executables.
3. Execute natively on 9front.
4. Initialize actual Mozilla runtime infrastructure.
5. Initialize actual Gecko.
6. Use actual SpiderMonkey.
7. Use actual Necko.
8. Use actual NSS with certificate verification.
9. Display the actual Firefox frontend.
10. Render real webpages through Gecko.
11. Execute real JavaScript through SpiderMonkey.
12. Load resources over HTTP and HTTPS.
13. Integrate with native Plan 9 input and graphics facilities.
14. Integrate with the native filesystem and process model.
15. Handle failure and cleanup correctly.
16. Have documented process and security boundaries.
17. Have reproducible build instructions.
18. Have meaningful automated tests.
19. Document unsupported functionality and target limitations.
20. Maintain a manageable relationship with upstream Mozilla.

A successful demonstration is not a completed port. A native Firefox port is the goal.

---

# PART XVII — IMMEDIATE ASSIGNMENT

## 77. First task: inspect, do not guess

When starting work in this repository, do not immediately generate platform code or modify large parts of Firefox.

First answer the following using evidence from the actual repository and target environment.

### Repository and source

1. What exactly is in the repository?
2. Is Mozilla source included, vendored, or referenced through a submodule?
3. Which upstream repository and exact revision are used?
4. Which files are already modified?
5. Which untracked files and directories exist?
6. What porting work already exists?
7. What tests and build scripts exist?

### Host and target

8. What is the development host OS and architecture?
9. What compilers, linkers, Rust tools, and build tools are installed?
10. Is a native 9front environment available?
11. Is Plan 9port available, and for what limited purpose is it being used?
12. Is there an existing cross-compilation setup?

### Toolchain feasibility

13. What target executable and object formats are required?
14. What ABI and runtime are required?
15. Can the available toolchain generate compatible target objects?
16. Can the required C++ runtime be provided?
17. Can Rust target the required environment?
18. Which dependencies cannot currently be built for the target?

### Platform integration

19. Which Mozilla abstractions are already portable?
20. Which facilities need a Plan 9 backend?
21. Which filesystem and process assumptions are incompatible?
22. Which threading and memory assumptions are incompatible?
23. Which graphics and widget facilities are missing?
24. Which networking and TLS integrations are missing?
25. What are the IPC, multiprocess, and sandbox blockers?

### Recommendation

26. What is the smallest technically meaningful next task?
27. What exact test will prove that task works?
28. What must not be changed yet because prerequisites are unresolved?

Produce the audit and roadmap. Then proceed with a safe, incremental implementation step once its prerequisites are verified. Do not wait for artificial approval for ordinary safe work, but do not make high-impact architectural changes based on assumptions.

---

# FINAL PROJECT STATEMENT

**GECKO9 IS A PORT OF THE REAL MOZILLA FIREFOX BROWSER TO NATIVE PLAN 9 / 9FRONT.**

Firefox already exists. The project is to bring its actual architecture to a new operating-system target.

Preserve Mozilla. Respect Plan 9. Understand the toolchain. Implement the missing native platform integration. Test every meaningful change. Document every limitation. Keep the port maintainable against upstream Firefox.

**DO NOT BUILD ANOTHER BROWSER. PORT FIREFOX.**
