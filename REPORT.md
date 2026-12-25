## Verdict

**No blocker found in the stock 9front kernel for a single-process JavaScript engine with its JIT on.** The work is in userspace: a cross toolchain, a small C runtime and pthreads layer, and a set of Gecko ports. No kernel change is required. No earlier Gecko9 notes were present in this project, so this report starts from source.

| # | Question | Answer on stock 9front | Confidence |
|---|---|---|---|
| 1 | SpiderMonkey JIT | **Yes, with no kernel change**, if W^X is turned off and code lives in one pre-attached segment | Kernel behaviour tested; SpiderMonkey itself not built |
| 2 | NSPR threads and sync | **Yes**, but implement *pthreads*, not only NSPR | Primitives tested; no pthread layer written |
| 3 | Static linking | **Viable** for a new non-GTK target; upstream builds no static libxul | Source only |
| 4 | Single process | **Possible for web content**; IPC code still has to compile and run in-process | Source only |

The largest unproven item is outside the four questions: **stock 9front has no C++ or Rust compiler and loads only a.out**. Every object has to be cross-compiled and converted, and that path has not been tried.

### What was examined

| Tree | Revision | Role |
|---|---|---|
| 9front, branch `front` of `9space-os/9front` | `5f9dfc40f` (2026-12-24) | **Stock** source. It is the merge base of 9space `main`. Official git.9front.org returned 404 from here, so the mirror was not cross-checked. |
| 9front release 11952 amd64, in QEMU (TCG, 2 CPUs) | installer image | **Stock** runtime tests |
| 9space `main` of the same repository | `e54b7b237` | Comparison only |
| Firefox `mozilla-firefox/firefox` | `878c1c96d8`, 164.0a1 | Gecko source |

Kernel paths below are under `sys/src/`. Only amd64 was examined.

## 1. JIT: executable memory and segflush

### Stock kernel rules

- **No `mmap`, no `mprotect`.** Permissions belong to a whole segment.
- A page is mapped no-execute if its segment has `SG_NOEXEC` **or `flushme == 0`** (`9/port/fault.c:253`; fetch fault at `:342`).
- `segflush` sets `flushme = 1` on the **whole segment**, not on the range passed (`9/port/segment.c:969`, `segflush1`).
- The page stays writable. So a flushed data segment is **writable and executable**.
- Stacks are created `SG_NOEXEC`, so they can never hold code.

### Runtime results (stock 11952, `probes/jit.c`, `probes/seg.c`)

| Test | Result |
|---|---|
| Call code in the malloc heap, no `segflush` | fault |
| Same after `segflush` | returns 42 |
| `segattach("memory")`, no `segflush` | fault |
| Same after `segflush` | returns 1 |
| Another `RFMEM` process writes and patches code, this one runs it, 20,000 rounds on 2 CPUs | 0 wrong |
| Code in another page of a flushed segment, and in memory grown afterwards | runs |

**Trap found while testing:** the first `malloc` blocks sit in the tail of the **Data** segment and later memory is in **Bss**. Flushing one does not make the other executable.

TCG does not model real instruction-cache or TLB timing. Repeat the cross-CPU test on hardware.

### What SpiderMonkey does today

- Reserves a range with `mmap(PROT_NONE)`, commits with `MAP_FIXED`, decommits back to `PROT_NONE` (`js/src/jit/ProcessExecutableMemory.cpp:443`).
- W^X is on by default: `writeProtectCode = true` (`js/src/jit/JitOptions.cpp:315`), applied with `mprotect` in `ReprotectRegion` (`ProcessExecutableMemory.cpp:934`).
- The same function returns early when `writeProtectCode` is false, so turning W^X off is an existing code path.
- The `__wasi__` branch of the allocator is **not** a fallback: it only calls `MOZ_CRASH`. A new backend is needed.

### Required mechanism (userspace only)

1. At C runtime start, **before the first `rfork`**, call `segattach(0, "memory", 0, N)` and `segflush` all of it. Gecko starts threads before `JS_Init`, so doing this in `JS_Init` is too late: a segment attached afterwards is not visible to existing threads (tested, see question 2).
2. New backend: *reserve* returns that segment, *commit* returns true, *decommit* calls `segfree`, `writeProtectCode = false`.
3. Lower `MaxCodeBytesPerProcess` from 2044 MiB (`ProcessExecutableMemory.h:26`) for the proof of concept. Only a 16 MiB segment was tested.
4. GC memory: `MapAlignedPages` (`js/src/gc/Memory.cpp:564`) needs an aligned-allocation backend with no `mmap`. Its WASI branch already uses `posix_memalign` and is a usable model. Disable decommit at first.
5. WebAssembly depends on fault handlers (`js/src/wasm/WasmFeatures.cpp:277`). If they are not installed, Wasm is reported unavailable and the JS JIT is unaffected. Defer Wasm.

### Kernel changes

**None for function.** Only if W^X is required: a per-page protect call. 9space has one (`segprot`), and **stock does not**, so nothing here relies on it. The security cost of going without is a writable and executable code region in one process that runs web content.

## 2. NSPR, rfork, stacks and segments

### What stock provides

| Need | Stock primitive | Evidence |
|---|---|---|
| Thread | `rfork(RFPROC\|RFMEM\|RFNOWAIT)` | `9/port/sysproc.c:28` |
| Wait and wake | `semacquire`, `tsemacquire`, `semrelease` on shared memory | `sysproc.c:1330`, `:1209` |
| Thread-local storage | `privalloc`, or anything in the private stack segment | `libc/9sys/callmain.c:19` |
| Own stacks | allocate on the heap and switch, as `libthread` does | `libthread/create.c:34` |

### What makes it unlike pthreads (tested, `probes/thr.c`)

- **The stack segment is private even with `RFMEM`** (`9/port/segment.c:288`). After a child wrote 2 to a global and to a local, the parent saw global 2 and local 1.
- **A pointer into a parent's stack reads stale data without faulting.** The parent held 8; the child read 7. Gecko passes stack objects between threads, so **every** thread, the main one included, must run on a heap stack before the first `rfork`.
- **A segment attached after `rfork` is not shared.** The child faulted.
- **Segment slots:** `NSEG` is 10 (`portdat.h:633`). A plain program could attach **5** segments in total, then got `virtual memory allocation failed`. Do not use a segment per mapping, stack, guard page or shared-memory handle.
- **No guard pages.** No `mprotect`, and spending a slot per thread is impossible. Rely on the engine's explicit stack-limit checks and add canaries. An overflow elsewhere silently corrupts the heap.
- The main stack segment is 16 MiB (`9/pc64/mem.h:48`), an ample home for per-thread data.
- 500 processes blocked on one semaphore at once on a 512 MiB VM. `tsemacquire` of 200 ms took 202 ms.

### APE cannot be the threading base

- **No semaphores in APE:** `pcc` found no declaration or symbol for `semacquire` or `semrelease`.
- **`select()` is unsafe across threads.** It does `rfork(RFREND)` and attaches its buffer segment in whichever process calls first (`ape/lib/ap/plan9/_buf.c:60`, `:64`). Tested (`probes/apesel.c`): the child could no longer `rendezvous` with its parent, and the parent's later `select` died with a write fault.
- `errno` *is* per process, because it points into the stack segment (`ape/lib/ap/plan9/callmain.c:30`). Child saw 4, parent saw 0.

### ABI facts any foreign-compiled code must handle

| Fact | Evidence | Consequence |
|---|---|---|
| Syscall return zeroes `RBX`, `RBP`, `R12`, `R13` | `9/pc64/l.s:959`; tested | SysV syscall stubs must save them. `R14`, `R15` survive. |
| No user TLS register: `FSbase` is zeroed, `wrfsbase` is an invalid opcode | `9/pc64/mmu.c:121`; tested | Build with emulated TLS in both C++ and Rust |
| Note delivery skips 256 bytes below `SP` first | `9/pc64/trap.c:443` | The 128-byte red zone survives notes (source only) |
| kencc passes the first argument in `RBP` and saves no registers | syscall stubs in `libc/9syscall/mkfile` | No existing 9front library can be linked in; everything is rebuilt |

### Recommended design

**Write a small pthreads layer and use NSPR's existing pthreads backend.** An NSPR-only port is not enough: `mozilla::Mutex` calls `pthread_mutex_*` directly (`mozglue/misc/Mutex_posix.cpp`), SpiderMonkey has its own `threading/posix`, and Rust std and libc++ need threads below NSPR.

- Thread create: heap stack, `rfork`, switch stacks in assembly before the child touches memory.
- Mutex and condition variable: atomics plus one semaphore per waiter.
- TSD and emulated TLS: a slot on the private stack segment.
- Exit and crash: one process exiting or faulting leaves the others alive. Add a note handler and an exit hook that kill the whole group.
- `PR_Poll` and `PR_Interrupt`: there is no `poll` syscall. Use one reader process per descriptor, heap ring buffers and a semaphore.
- Sockets: NSPR's BSD socket calls must be mapped to `/net`. This is separate work and not needed for a local-file proof of concept.
- Stack sizes to honour: XPCOM threads 256 KiB (`nsIThreadManager.idl:55`), JS helpers about 2 MiB (`InternalThreadPool.cpp:23`).

9space's `sys/src/ape/lib/ap/gnu/pthread.c` follows this shape using `rfork` and semaphores. It is a **design reference only**: it is built with 9space's GCC and APE changes and was not run on stock.

## 3. Dynamic loading and static linking

### Which dependencies need it

| Dependency | Mechanism | Truly required? | Static route |
|---|---|---|---|
| libxul from the launcher | `dlopen` + `XRE_GetBootstrap` (`nsXPCOMGlue.cpp:453`) | No | Link and call `XRE_GetBootstrap` directly (`toolkit/xre/Bootstrap.cpp:119`) |
| NSS softoken and freebl | PKCS#11 module load, freebl loader | No | `MOZ_NSS_STATIC` (`security/moz.build:22`), today set for iOS. `NSS_STATIC_SOFTOKEN` pulls `freebl_static`. Its library list omits ssl and smime: extend it. |
| NSS root certificates | `nssckbi` | No | Fallback `LoadLoadableRootsFromXul()` exists (`nsNSSComponent.cpp:709`) |
| NSPR `PR_LoadLibrary` | `prlink.c` | Only for callers that remain | `PR_LoadStaticLibrary` takes a symbol table (`prlink.c:851`). The file has `#error no dll strategy` (`:148`), so a Plan 9 branch is needed. |
| `mozglue` | static on Linux already | No | Nothing to do |
| lgpllibs, gkcodecs, sqlite, NSPR | shared libraries in the build | No | Change to static libraries |
| ffvpx, system FFmpeg, VA-API | runtime linkers | No, for a proof of concept | Disable media decoding |
| GL, EGL, Vulkan | `dlopen` | No | Software WebRender |
| GTK, D-Bus, CUPS, speechd, libnotify, libsecret, ATK | `dlopen` or GTK linkage | No | Not present in a new widget backend |
| js-ctypes | `dlopen` + libffi | Only for privileged JS that uses it | `--disable-ctypes`; audit front-end users |
| GMP and CDM plugins (OpenH264, Widevine) | `PR_LoadLibraryWithFlags` (`GMPLoader.cpp:217`) | **Yes, inherently** | Drop them. No DRM video. |
| Third-party PKCS#11, native extensions | user-supplied modules | **Yes, inherently** | Drop |

Nothing needed to parse, style, lay out, run script or do TLS inherently requires runtime loading.

### Is static linking viable?

**Technically yes, as a new build configuration. It is not one Firefox offers.** The major blockers:

1. **No static libxul target.** `toolkit/library/moz.build:23` builds a shared library only.
2. **The only Unix toolkit is GTK3** (`toolkit/moz.configure:648`). Headless is a runtime mode inside the GTK build. A `plan9` toolkit has to be created, starting from `widget/headless`.
3. **Unknown target OS.** `split_triplet` (`build/moz.configure/init.configure:457`) has no Plan 9 case.
4. **No compiler on stock.** Cross-compile with clang and rustc (Gecko requires Rust 1.95 or later) to static ELF, then convert to a.out. **Untried.**
5. **No usable C or C++ library.** kencc objects are ABI-incompatible. libc, libm, libc++ and pthreads must be built with the cross compiler.
6. **No Plan 9 in Rust's ecosystem** as vendored: `third_party/rust/libc` has no Plan 9 module, and every crate that switches on OS needs a case. 9space has a Rust port with crate patches, but it links with 9space's GCC into ELF and its JIT needs `segprot`.
7. **Link-level risks:** duplicate symbols (bundled and system-style copies of libraries), static constructor order, symbol-visibility and `dlsym(RTLD_DEFAULT)` assumptions (for example `util/NativeStack.cpp`). Not measured until a link is attempted.

## 4. Without the multiprocess architecture

### What exists

- `BrowserTabsRemoteAutostart()` returns false if `MOZ_FORCE_DISABLE_E10S=1` (`toolkit/xre/nsAppRunner.cpp:576`, `:602`). Official builds (`MOZILLA_OFFICIAL`) honour it only under automation, so build unofficially.
- Fission is then forced off.
- `dom/ipc/InProcessParent` and `InProcessChild` carry actors within one process.
- `PDMFactory` has a parent-process path for decoders.

This is a test configuration, **not a supported product mode**. Expect assertions and features that quietly assume a content process.

### Settings for a minimum single process

| Setting | Value |
|---|---|
| `MOZ_FORCE_DISABLE_E10S` | `1` |
| `layers.gpu-process.enabled` | `false` |
| `media.rdd-process.enabled` | `false` |
| `media.utility-process.enabled` | `false` |
| `dom.ipc.forkserver.enable` | `false` |
| `extensions.webextensions.remote` | `false` (Firefox sets `true`, `browser/app/profile/firefox.js:70`) |
| Socket process, GMP process | not started; exact switches **not yet verified** |

### What still assumes IPC

| Component | Why it remains | Work on 9front |
|---|---|---|
| IPC I/O thread and broker node | Started by layout init (`layout/build/nsLayoutModule.cpp:79`, `ipc/glue/IOThread.cpp:112`) | Must run. Needs a message pump with no libevent `poll`. |
| Compositor, ImageBridge, canvas, render threads | IPDL protocols between threads (`gfx/thebes/gfxPlatform.cpp`) | Must run; in-process |
| Shared memory: font list, preference map, UA style sheets | `shm_open`, `mmap`, memfd (`ipc/glue/SharedMemoryPlatform_posix.cpp:267`) | **New backend.** In one address space, a reference-counted heap buffer can stand in; do not use a segment per handle. Read-only and frozen semantics must be emulated. |
| Posix IPC channel | `socketpair`, `sendmsg`, `SCM_RIGHTS` (`ipc_channel_posix.cc:289`) | Must compile and link; unused with no children. Stub. |
| Process launcher and fork server | `fork` (`process_util_linux.cc`) | Stub, and assert it is never reached |
| `about:` pages marked `URI_MUST_LOAD_IN_CHILD` | `AboutRedirector.cpp` | Behaviour without e10s **not verified** |
| WebExtensions, browser chrome | front end is developed for remote tabs | Out of scope for the proof of concept |

**Conclusion:** processes can be removed; the IPC *layer* cannot, short of a large rewrite.

## Smallest viable proof of concept

A full Firefox window is the wrong first target: it adds a new widget backend, the browser front end and most of the ports at once. Go in gates, each with a test that can fail.

| Gate | Deliverable | Passes when | Retires |
|---|---|---|---|
| **M0** | clang static ELF, converted to a.out, own startup code and syscall stubs | A C++ program with static constructors runs on stock | The largest unknown |
| **M1** | libc subset, emulated TLS, pthreads, libc++ | Thread, mutex, condvar and TLS stress test passes for hours on 2+ CPUs | Question 2 |
| **M2** | SpiderMonkey shell, `--disable-jit`, `--without-intl-api` | `jit-test` basics run | Rust target, GC memory |
| **M3** | Same shell with the JIT | A hot loop is Ion-compiled and results match M2 | Question 1 |
| **M4** | Static, single-process Gecko with a `plan9` headless toolkit | Renders a local HTML file with script to a PNG | Questions 3 and 4 |
| **M5** | `/dev/draw` window, keyboard and mouse | The page is visible and clickable | Native Gecko, the first thing fair to call a browser |

**Smallest proof that matters: M3.** **Smallest native Gecko proof: M4.** Firefox's own UI comes after M5.

M2 still needs Rust: SpiderMonkey links the `jsrust` static library (`js/src/rust`).

## Dependency map

Each item needs the items indented under it. `[stock]` exists and was tested or read; `[new]` userspace code to write; `[port]` Gecko change; `[risk]` untried.

```
M5 window + input
├─ [new] /dev/draw, /dev/mouse, /dev/kbd widget code
└─ M4 headless Gecko: HTML file to PNG
   ├─ [port] plan9 widget toolkit (replaces GTK)
   ├─ [port] static libxul; NSS, NSPR, sqlite static
   ├─ [port] single process: shared-memory backend, message pump, IPC stubs
   ├─ [port] Rust crates for target_os = plan9
   ├─ [new]  file I/O, poll and pollable events in NSPR
   └─ M3 SpiderMonkey with JIT
      ├─ [new]  executable segment reserved before first rfork
      ├─ [port] ProcessExecutableMemory backend, W^X off
      ├─ [stock] segattach + segflush
      └─ M2 SpiderMonkey, JIT off
         ├─ [port] GC page allocator without mmap
         ├─ [port] Rust jsrust, ICU left out
         └─ M1 runtime
            ├─ [new]  pthreads on rfork + semaphores, heap stacks
            ├─ [new]  emulated TLS, process-group exit and crash handling
            ├─ [new]  libc subset, libc++
            ├─ [stock] rfork, semacquire, privalloc
            └─ M0 toolchain
               ├─ [risk] clang/rustc ELF to Plan 9 a.out
               ├─ [new]  crt0, syscall stubs saving RBX RBP R12 R13
               └─ [stock] amd64 syscall interface, a.out loader
```

## Open items

1. Can ELF-to-a.out conversion carry `.init_array`, alignment and a text image of libxul's size? (M0)
2. Does a segment of hundreds of MiB attach and `segflush` cleanly?
3. Cross-CPU code patching on real hardware.
4. `segfree` behaviour on a flushed segment under load.
5. Semaphore wake cost: `semwakeup` scans a per-segment list linearly (`sysproc.c:1209`), and Gecko has many waiters.
6. Note handlers with floating point, needed before Wasm or a profiler.
7. Socket process and GMP switches; `about:` pages without e10s.
8. Licence review before borrowing code from 9space or its ports.

No kernel or Gecko source was modified. The only code written is the test programs in `gecko9/probes/`.
