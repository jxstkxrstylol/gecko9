# Gecko9 Repository Audit

**Audit date:** 2026-12-27  
**Last revised:** 2026-12-27 (added pinned external Firefox/9front source evidence and Rust/9front probe results)  
**Repository root:** `/home/jxstkxrsty/gecko9`  
**Directive read:** `AGENTS.md` (1,034 lines, read in full; committed in `0f1431a`)  
**Scope:** Inspection and investigation only. No Gecko implementation files were modified, no cleanup or destructive Git operations were run, and `m3/`, `m2d/native.log`, and `AGENTS.md` were not altered by this revision.

## Verdict

- **CONFIRMED:** The repository does **not** contain Mozilla Firefox, Gecko, SpiderMonkey, NSPR, NSS, Necko, XPCOM, mozglue, the Firefox frontend, or any Mozilla build files.
- **CONFIRMED:** No Firefox source is vendored, checked out as a submodule, or patched inside this repository. A complete external checkout is pinned at `/home/jxstkxrsty/firefox-878c1c96` (branch `pinned`, HEAD `878c1c96d85577adc5109424749cafb2035bdb83`, clean, 497,981 tracked files, version `164.0a1`). The stock 9front release 11952 source is extracted outside the repository at `/home/jxstkxrsty/9front-source-11952`.
- **CONFIRMED:** The committed work is a small freestanding amd64 runtime/toolchain proof of concept (`m0` through `m2d`). It does not yet build or run any Mozilla component.
- **CONFIRMED:** The `m3/` directory was initially observed (2026-12-27 15:02) with a custom browser-like stack: QuickJS, a hand-written HTML parser/DOM, CSS engine, layout engine, software renderer, image encoder, HTTP client, and tests. That stack is a replacement engine, not Firefox, and conflicts with `AGENTS.md` §1, §4, and §75. At the final check (2026-12-27 15:12) `m3/` contained only ignored build objects (`m3/build/*.o`), `m3/gecko9m3.elf`, and an empty `m3/evidence/`; the source files were no longer present in the working tree. This investigation did not modify or delete `m3/`. If restored, it must not be treated as Gecko9 progress or committed as part of the Firefox port.
- **IMPLEMENTED (investigation only):** The Firefox revision and stock 9front source are now pinned/inspected externally. Firefox is pinned to `878c1c96d85577adc5109424749cafb2035bdb83` and requires Rust `1.95.0`; the stock 9front amd64 kernel loads Plan 9 a.out executables and lacks `mmap`/`mprotect`/`poll` syscalls. Rust host probes show `core`+`alloc` can compile for a custom Plan 9 target to ELF64, while full `std` fails in `libc` and no Rust artifact has been linked or executed natively on 9front.
- **BLOCKED:** Firefox cannot be configured or built for 9front yet: `build/moz.configure/rust.configure` requires a target present in `rustc --print target-list` and requires a working Rust `std` `println!` compile; upstream Rust has no Plan 9 target or PAL, vendored Firefox/Rust `libc` has no Plan 9 module, and no a.out-compatible Rust linker/native execution path exists.
- **UNKNOWN:** Whether any claimed native M0/M1/M2 test pass has been reproduced under controlled, reproducible conditions. Most evidence is prose in `TEST_RESULTS.md`; one raw serial log exists and is now tracked (`m2d/native.log`). No QEMU/9front VM process was running at the final check.

## Git State and Working Tree

**Confirmed by `git status --porcelain=v2 --branch`, `git log`, `git remote -v`, and `git submodule status`:**

- Branch: `master`
- Upstream: `origin/master` at `02486ba20c12109d219a66f4c2bf507633042a71`
- `HEAD`: `0f1431a` (`Repo audit and M2.3 serial log`); parent `a255081` (`WIP: M2.3, untested, adds 9front serial driver`).
- Ahead of upstream by 2 commits.
- Remote: `https://github.com/jxstkxrstylol/gecko9.git`
- No tags, no submodules, no staged changes.
- Commit `0f1431a` added the five audit/planning documents plus tracked `AGENTS.md` and `m2d/native.log` (those two were untracked at the first 15:02 audit snapshot).
- Working tree before this document revision: clean. This revision only updates the five audit documents; it does not change code or commit anything.
- `git ls-files --others --exclude-standard` returns nothing. `m3/` is no longer listed by Git because its remaining contents are ignored (`*.o`, `*.elf`) or empty (`m3/evidence/`); its source files observed earlier are absent.
- Ignored build outputs present on disk: `m0/m0.elf`, `m1src/*.elf`, `m2/hostrun`, `m2/m2a-rebuilt.elf`, `m2b/m2b.elf`, `m2c/m2c.elf`, `m2d/m2d.elf`, `m3/build/`, `m3/gecko9m3.elf`, `tools/__pycache__/`.
- Preserved archive material: `gecko9.zip` and `_.git/`. `Archives changed.txt` states files were renamed inside the zip (`.git` to `_.git`). `_.git/` is present on disk but is not tracked by `git ls-files` and is not listed by `git status`.
- Root binaries `m1`, `m12`, `m13`, plus milestone binaries under `m0/`, `m1src/`, `m2/`, `m2b/`, `m2c/`, and `m2d/` are tracked despite the `.gitignore` rules.

**Safety status:** No user work was removed or overwritten by this investigation. The five audit/planning documents were originally added by `0f1431a` and are revised here; `m3/`, `m2d/native.log`, and `AGENTS.md` were not modified by this revision.

## Directory and Source Inventory

| Path | Tracked? | Observed contents | Assessment |
| :--- | :--- | :--- | :--- |
| `AGENTS.md` | Yes | Master project directive, 1,034 lines | Authoritative instructions; conflict with `m3/` noted below; tracked in `0f1431a` |
| `README.md` | Yes | Project summary and milestone table | Claims M0/M1/M2.0–M2.2 native PASS; stops before M2.3 and `m3` |
| `REPORT.md` | Yes | Dated 2026-12-24 feasibility report | Useful preliminary investigation; Firefox commit/version claim matches pinned external checkout; 9front mirror claim not checked |
| `probes/` | Yes | `jit.c`, `seg.c`, `abi.s`, `abimain.c`, `thr.c`, `apesel.c`, `RESULTS.txt` | Kernel/ABI probe sources and captured results |
| `m0/` | Yes | `crt0.s`, `m0.cc`, `plan9.ld`, `elf2aout.py`, `hostrun.c`, `Makefile`, `TEST_RESULTS.md`, binary artifacts | Static ELF-to-a.out proof of concept, static constructors, syscall stub |
| `m1src/` | Yes | `crt0.s`, `rt.h`, `m1.cc`, `m12.cc`, `m13.cc`, `Makefile`, `TEST_RESULTS.md` | Freestanding threads, mutexes, condition variables, emulated TLS, crash notes |
| `m2/` | Yes | `pages.h`, `m2a.cc`, `hostrun.c`, `Makefile`, `TEST_RESULTS.md` | `brk`/`segfree` aligned page allocator prototype |
| `m2b/` | Yes | `start_args.s`, `libc.cc`, `libc.h`, `m2b.cc`, `Makefile`, `TEST_RESULTS.md` | Native `argc`/`argv`, string/memory routines, raw file I/O |
| `m2c/` | Yes | `crt0.s`, `m2c.cc`, `Makefile`, `TEST_RESULTS.md` | Integrated M1 runtime + M2.1 libc + M2.0 allocator |
| `m2d/` | Yes | `format.cc`, `libc23.h`, `m2d.cc`, `Makefile`, `native.log` (tracked in `0f1431a`) | Formatted output implementation and tests; native log now tracked |
| `m3/` | Ignored/no | Initial audit observed 84 files / 85,539 lines (QuickJS + custom DOM/CSS/layout/renderer/HTTP). Final 15:12 check: only ignored `build/*.o`, `gecko9m3.elf`, empty `evidence/`; source files absent | **Forbidden custom browser/replacement engine if restored; do not integrate; untouched by this revision** |
| `tools/p9.py` | Yes | Serial-console daemon/client for `/tmp/opencode/gecko9-vm` | Test harness only; hardcodes external `/tmp` path |
| `gecko9.zip` | Yes | 99-entry earlier snapshot archive | Historical artifact, not Firefox source |
| `qemu.pid` | Yes | Contains `8033` | **Stale**; earlier active QEMU PID observed as `18137`; no QEMU/`p9.py` process was running at final check |
| `r` | Yes | Plan 9 rc script copying `/n/f/m0` to `/tmp/m0` | Manual test helper |
| `LICENSE` | Yes | GNU AGPL v3 text | Project license |

## External Pinned Sources and Probe Artifacts (Outside Repository)

All paths below are outside `/home/jxstkxrsty/gecko9` and are not tracked by this repository.

| Path | Status | Verified evidence |
| :--- | :--- | :--- |
| `/home/jxstkxrsty/firefox-878c1c96` | **CONFIRMED** complete, clean pinned checkout | Branch `pinned`; HEAD `878c1c96d85577adc5109424749cafb2035bdb83`; `git status` clean; 497,981 tracked files; `browser/config/version.txt` and `browser/config/version_display.txt` are `164.0a1`. |
| `/home/jxstkxrsty/9front-source-11952` | **CONFIRMED** extracted stock 9front release 11952 source | Source inspected read-only; key evidence cited below and in `PLATFORM_FEASIBILITY.md`. |
| `/home/jxstkxrsty/rust-9front-probe` | **CONFIRMED** host-side Rust investigation artifacts | Isolated `RUSTUP_HOME`/`CARGO_HOME`; stable `rustc 1.101.0 (4fe83d837 2026-12-22)` and nightly `rustc 1.103.0-nightly (087137af9 2026-12-26)`, both LLVM 23.1.8; `rust-src-1.101.0`; custom `plan9.json`; `build-core-alloc.log`, `build-std-full.log`, `core-alloc-probe/`. |

### Verified Firefox source facts (pinned checkout)

- **CONFIRMED:** Firefox requires Rust `1.95.0`: `Cargo.toml:160` declares `rust-version = "1.95.0"`, and `python/mozboot/mozboot/util.py:23` defines `MINIMUM_RUST_VERSION = "1.95.0"`.
- **CONFIRMED:** `Cargo.lock` contains 904 locked packages; `third_party/rust/` contains 632 vendored directories.
- **CONFIRMED:** Vendored `third_party/rust/libc` is version `0.2.186` and contains zero `plan9`/`9front` references; the whole `third_party/rust` tree contains zero `plan9`/`9front` references in `.rs`/`.toml` files. `Cargo.lock` records 82 packages with a direct `libc` dependency.
- **CONFIRMED:** `build/moz.configure/rust.configure` selects Rust targets from `rustc --print target-list` (line 308), dies with `Don't know how to translate {} for rustc` if no matching target is found (line 488), and `assert_rust_compile` (lines 497–581) compiles `pub extern "C" fn hello() { println!("Hello world"); }` (line 505) for host and target.
- **CONFIRMED:** Plan 9/9front mentions in the Firefox tree outside `third_party/rust` are limited to `config.guess`/`config.sub` under `nsprpub/build/autoconf`, `intl/icu/source`, and `build/autoconf`; there is no Plan 9 Rust target or platform backend in the source.
- **CONFIRMED:** The pinned revision matches `REPORT.md`'s claimed Firefox commit/version (`878c1c96d8`, `164.0a1`); the earlier `m2/TEST_RESULTS.md` citation of `76881a5e` remains inconsistent with the pinned tree.

### Verified 9front source facts (release 11952)

- **CONFIRMED:** Stock 9front amd64 expects Plan 9 a.out executables: `sys-src/9/pc64/dat.h:32` defines `AOUT_MAGIC (S_MAGIC)`, and `sys-src/9/port/sysproc.c:391-392` reads the `Exec` header and accepts the file only when `magic == AOUT_MAGIC` (otherwise tries `#!` scripts).
- **CONFIRMED:** `sys-src/libc/9syscall/sys.h` includes `RFORK=19`, `SEGATTACH=30`, `SEGDETACH=31`, `SEGFREE=32`, `SEGFLUSH=33`, `RENDEZVOUS=34`, `SEMACQUIRE=37`, `SEMRELEASE=38`, `TSEMACQUIRE=52`, and `_NSEC=53`; it has no `mmap`, `mprotect`, `poll`, or `epoll` syscalls.
- **CONFIRMED:** Native libc headers expose `rfork`, `rendezvous`, `semacquire`/`semrelease`/`tsemacquire`, `qlock`, `dial`/`announce`/`listen`/`accept`, `open`/`read`/`stat`/`dirread`, `nsec`/`time`, `getenv`/`putenv`, and `notify`/`atnotify` (`sys-include/libc.h`).
- **CONFIRMED:** Stock 9front APE headers lack `pthread.h`, `sys/mman.h`, `poll.h`, `sys/epoll.h`, `semaphore.h`, and `dlfcn.h`, and APE has no `clock_gettime` declaration/implementation; APE does provide `sys/socket.h`, `netdb.h`, `select.h`, `sys/stat.h`, and compatibility sources such as `fork.c`, `signal.c`, `exec*`, `wait.c`, and socket/`getaddrinfo` code.
- **CONFIRMED (prior ISO listing):** The stock 9front ISO `/amd64/bin` contains `6c`, `6l`, `ape`, `pcc`, and `yacc`, but no `rustc`, `cargo`, `gcc`, or `clang`. Native linker `6l` source (`sys-src/cmd/6l/obj.c`) parses Plan 9 object/a.out files and contains no ELF loader; `6l`/`6c`/`6a` contain no ELF handling.
- **CONFIRMED (host-side investigation only):** No native 9front execution was performed for the Rust probes. No QEMU target process was running at the final check.

### Untracked `m3/` conflict details

**CONFIRMED evidence from the initial 15:02 audit snapshot (before the source files disappeared):**

- `m3/Makefile:1` described `m3` as a "freestanding native 9front engine build"; it compiled QuickJS (`quickjs/quickjs.c`, `libregexp.c`, etc.) and M3 C++ sources.
- `m3/quickjs/VERSION` was `2026-06-04`; `m3/quickjs/LICENSE` was MIT.
- `m3/src/dom.h:1` implemented a custom HTML parser/DOM; `m3/src/css.h:1` a CSS subset; `m3/src/layout.h:1` a custom layout engine; `m3/src/render.cc:1-2` a custom software renderer using `font8x8.h`.
- `m3/src/qjs.cc:1` integrated QuickJS, not SpiderMonkey.
- `m3/src/net.cc:75-77` rejected `https://` with `"https: not supported (no native TLS in M3)"`.
- `m3/src/runtime.cc:1-5` documented a custom allocator, C-library shims, and "pthread stubs (M3 is single-threaded)".
- `m3/src/runtime_math.cc:5` referred to `m3/DESIGN.md`, which did not exist.
- `m3/evidence/` was empty.
- `/tmp/opencode/gecko9-vm/serial.log` (outside repository, non-versioned) recorded M3 selftest runs ending in failures; the last recorded failure was `M3 FAIL (framebuffer): fb: render not deterministic` and `M3 RESULT: FAIL`.
- No Mozilla/SpiderMonkey/Gecko component was imported by `m3/`.
- **Current state (final check):** only `m3/build/*.o`, `m3/gecko9m3.elf`, and empty `m3/evidence/` remain; the source files are absent. This investigation did not modify or delete `m3/`.

**Conclusion:** `m3/` was a separate replacement browser stack and must never be treated as Firefox/Gecko9 progress. Preserve whatever remains untouched; do not commit, build upon, or present it as Firefox/Gecko9. Moving/quarantining/restoring it requires an explicit user decision.

## Mozilla Source and Upstream Identity

- **CONFIRMED ABSENT FROM REPOSITORY:** No `moz.configure`, `moz.build`, `Cargo.toml`, `Cargo.lock`, or Mozilla source directories (`xpcom/`, `mozglue/`, `nsprpub/`, `widget/`, `gfx/`, `toolkit/`, `ipc/`, `security/`, `netwerk/`, `dom/`, `js/`, `media/`, `image/`, `layout/`, `browser/`, `build/`, `third_party/rust/`) exist in the repository. No submodule pins, vendored Mozilla source, or downstream Mozilla patches are present.
- **CONFIRMED (external pin):** Complete Firefox checkout at `/home/jxstkxrsty/firefox-878c1c96`: branch `pinned`, HEAD `878c1c96d85577adc5109424749cafb2035bdb83` (clean), 497,981 tracked files, version `164.0a1` (`browser/config/version.txt`). This matches `REPORT.md`'s claimed Firefox commit `878c1c96d8` and version; the `9space-os/9front` git mirror commit `5f9dfc40f` from `REPORT.md` was not checked; stock release 11952 source was extracted instead at `/home/jxstkxrsty/9front-source-11952`.
- **CONFIRMED (external pin):** Pinned Firefox requires Rust `1.95.0` (`Cargo.toml:160`, `python/mozboot/mozboot/util.py:23`); `Cargo.lock` has 904 packages; `third_party/rust` has 632 directories; vendored `libc 0.2.186` and all of `third_party/rust` contain zero `plan9`/`9front` references.
- **CONFIRMED (external pin):** Firefox's `build/moz.configure/rust.configure` requires the target to appear in `rustc --print target-list` (line 308; fatal error at line 488) and requires a working target `std` compile using `println!` (`assert_rust_compile`, lines 497–581).
- **CONFIRMED complexity:** No Firefox build, configure run, Gecko initialization, or browser test has been performed for Plan 9.
- **CONFIRMED inconsistency:** `m2/TEST_RESULTS.md:68` cites a different Firefox commit, `76881a5e`, for `js/src/gc/Memory.h`; it does not match the pinned revision and no `js/src/gc/Memory.h` from that citation has been verified.

## Build Scripts and Test Layout

- No top-level `Makefile` or CI configuration.
- Per-component `Makefile`s:
  - `m0/Makefile`: GCC static link, Python `elf2aout.py`, optional host emulation `hostrun`.
  - `m1src/Makefile`: GCC/Clang freestanding C++ binaries `m1`, `m12`, `m13`; host target runs `m0/hostrun`.
  - `m2/Makefile`: Clang++ static `m2a-rebuilt` plus host emulation.
  - `m2b/Makefile`, `m2c/Makefile`, `m2d/Makefile`: Clang++ `-nostdlib -static -no-pie`; convert ELF to a.out via `m0/elf2aout.py`.
  - `m3/Makefile` (observed earlier; source files currently absent from `m3/`): Clang/Clang++ freestanding custom M3 stack with QuickJS; also converted via `m0/elf2aout.py`.
- All target builds use custom linker scripts (`plan9.ld`) and fixed absolute addresses. There is no reproducible target VM provisioning script in the repository; `tools/p9.py` assumes an already-running VM under `/tmp/opencode/gecko9-vm`.
- Pinned external Firefox source has its own Mozilla build system (`moz.configure`, `moz.build`, `Cargo.toml`, `Cargo.lock`); no Plan 9 target configuration or build attempt exists.

## Test Evidence Assessment

The audit did **not** re-run project tests; results below distinguish repository claims from files observed.

| Area | Repository evidence | Audit assessment |
| :--- | :--- | :--- |
| Kernel/ABI probes | `probes/RESULTS.txt:1-56`, sources under `probes/` | **OBSERVED (historical record):** syscall register clobbering, `wrfsbase` fault, segment-share behavior, `segflush` behavior, `select`/APE failure. Not re-executed. |
| M0 | `m0/TEST_RESULTS.md:1-24` says "not yet run on 9front", only GCC host emulation documented; `README.md:10` claims 9front PASS | **CONFLICT / UNKNOWN:** no native M0 transcript in repository; README contradicts TEST_RESULTS. |
| M1.1 / M1.2 | `m1src/TEST_RESULTS.md:5-51` documents host emulation; native M1.1 output described as user-reported; M1.2 native 20/20 described from user screenshots | **OBSERVED (prose only):** no raw native logs or screenshots in repository; not re-executed. |
| M1.3 | `README.md:13` claims 9front PASS; `m1src/TEST_RESULTS.md:53-57` says "not yet run on 9front" and describes Linux host emulation only | **CONFLICT / UNKNOWN:** native M1.3 pass not substantiated in repository files. |
| M2.0 | `m2/TEST_RESULTS.md:3-20` reports native PASS on 9front 11952 using `m2/m2a`; SHA-256 of `m2/m2a` and `m2/m2a-rebuilt` both `a3aced…e864e` (confirmed) | **OBSERVED (documented):** binary hash matches; no raw native log in repo; not re-executed. |
| M2.1 | `m2b/TEST_RESULTS.md:3,26-70` reports native PASS and guest hash match | **OBSERVED (documented):** no raw native log in repo; not re-executed. |
| M2.2 | `m2c/TEST_RESULTS.md:3,35-60,108-122` reports native PASS for rebuilt M1 and integrated M2.2 binary | **OBSERVED (documented):** no raw native log in repo; not re-executed. |
| M2.3 | Commit `a255081` says "M2.3, untested"; `m2d/native.log` (now tracked in `0f1431a`) contains full serial transcript ending `M2.3 PASS` at line 123; no `m2d/TEST_RESULTS.md`; README stops at M2.2 | **OBSERVED (raw log):** transcript exists and records pass; documentation and commit message remain stale/inconsistent; not re-run by this audit. |
| M3 | Initially observed `m3/` custom stack; final check shows only ignored build artifacts and empty `m3/evidence/`. `/tmp/opencode/gecko9-vm/serial.log` recorded failing selftests. | **CONFIRMED non-compliant replacement stack; BLOCKED as Gecko9 work.** Not a Firefox test. |
| Rust/9front probe | `/home/jxstkxrsty/rust-9front-probe/{plan9.json,build-core-alloc.log,build-std-full.log,core-alloc-probe}` | **OBSERVED (host-side only):** `core`+`alloc` compiled for custom target to ELF64; full `std` failed on `libc` unresolved `unistd`; no target built-in, no native link/run. |
| Firefox/Gecko | External pinned checkout `/home/jxstkxrsty/firefox-878c1c96`; no build/test | **BLOCKED:** source and revision verified, but no Plan 9 Rust target/PAL, no target build, no native Firefox/Gecko tests. |

## Host Toolchain and Target Environment

**CONFIRMED by host commands on 2026-12-27:**

- Host OS: Linux Mint, kernel `6.14.0-29-generic`, `x86_64`.
- Compilers/linkers: `gcc`/`g++` 13.3.0, `clang`/`clang++` 18.1.3, `ld.lld` 18.1.3, GNU `ld` 2.42.
- Host build tools: GNU Make 4.3, Python 3.12.3, QEMU 8.2.2.
- Rust: not on `PATH` (`rustc`, `cargo`, `rustup` absent globally), but installed in isolation under `/home/jxstkxrsty/rust-9front-probe/{rustup,cargo}` with `RUSTUP_HOME`/`CARGO_HOME` pointed there:
  - stable `rustc 1.101.0 (4fe83d837 2026-12-22)`, LLVM 23.1.8;
  - nightly `rustc 1.103.0-nightly (087137af9 2026-12-26)`, LLVM 23.1.8;
  - `rust-src-1.101.0` source archive/extract; custom target `plan9.json`.
  - **CONFIRMED:** Both toolchains report zero matches for `plan9`/`9front` in `--print target-list` (336 stable targets checked); `--target x86_64-unknown-plan9` fails with `error loading target specification: could not find specification for target "x86_64-unknown-plan9"`.
  - **CONFIRMED:** Upstream `rust-src-1.101.0` has no Plan 9 PAL (`library/std/src/sys/pal/mod.rs` selects `unix` or `unsupported`) and its vendored `libc-0.2.191` has no Plan 9 code; full `std` build fails at `libc-0.2.191/src/new/mod.rs:290:17` (`unresolved import unistd`). `core`+`alloc` do compile for the custom target.
- Native 9front target tools: not present on host `PATH` (`6c`, `6l`, `6a`, `6ar`, `kenc` absent). Stock 9front release 11952 source is extracted at `/home/jxstkxrsty/9front-source-11952` (contains `sys-src`, `sys-include`, `amd64-include`; `6c`/`6l`/`6a` sources under `sys-src/cmd`). Prior ISO inspection found `/amd64/bin` has `6c`, `6l`, `ape`, `pcc`, `yacc`, but no `rustc`, `cargo`, `gcc`, or `clang`.
- Plan 9port: installed under `/usr/local/plan9` (contains `bin/9`, `9c`, `9l`), not in `PATH`; no repository Makefile uses it. `probes/RESULTS.txt:8` records `pcc -o apesel apesel.c -l9`, and `probes/apesel.c:4` defines `_PLAN9_SOURCE`. It is not used as the target build and is not proof of native 9front compatibility.
- Target test environment: **no QEMU or `tools/p9.py` process was running at final check** (`ps` returned none). Earlier in the session, a QEMU 8.2.2 VM (PID `18137`, `-m 2048 -smp 2`) booted `/tmp/opencode/gecko9-vm/9front-serial.iso` to a serial `term%` prompt:
  - Boot log identified `pc64.bootfs: Thu Jul 30 07:08:11 GMT 2026`, fingerprint `0368af54765999c0feb827d1038ac2c575379162`.
  - The booted ISO SHA-256 was `2adb5da4…6ebc0d6`, different from `/home/jxstkxrsty/9front-11952.amd64.iso` (`ee90b5e8…173fd9`). `/tmp/opencode/iso-check/new-plan9.ini` differed from stock `plan9.ini` in console/display settings (`console=0`, `mouseport=ps2`, `monitor=vesa`, `vgasize=text`). That VM was a repacked test boot image, not the stock ISO byte-for-byte.
  - The prior VM was serial/text only; boot log reported `rio: can't open display: initdisplay: /dev/draw/new: file does not exist: '/dev/draw'`. No graphical target environment has been demonstrated.
  - `qemu.pid` in the repository (`8033`) does not match the earlier active PID (`18137`).
  - All VM state and logs under `/tmp/opencode/` were outside version control and ephemeral (note: `/tmp/opencode` was observed to be cleared by server restarts; persistent probe artifacts are under `/home/jxstkxrsty/rust-9front-probe`).

## Documentation Discrepancies and Limitations

- `README.md:5-16` claims native PASS for M0, M1.1–M1.3, and M2.0–M2.2, while:
  - `m0/TEST_RESULTS.md:3` says "not yet run on 9front".
  - `m1src/TEST_RESULTS.md:53-57` says M1.3 is not yet run on 9front.
  - `README.md` omits M2.3 even though `m2d/native.log` records `M2.3 PASS`.
- `README.md:3` says "unmodified stock 9front"; the earlier observed active test boot image was repacked with altered `plan9.ini` (serial console). The stock 9front 11952 source is now extracted at `/home/jxstkxrsty/9front-source-11952`, but the repacked VM image remains outside version control and no VM was running at final check.
- `REPORT.md` references external source trees not stored in this repository; its Firefox commit/version now matches the pinned external checkout, while its 9front mirror commit `5f9dfc40f` was not checked against the extracted release 11952 source. `m2/TEST_RESULTS.md` still cites a different Firefox commit `76881a5e`.
- `REPORT.md:248` says the only code written is in `probes/`; subsequent commits add `m0`, `m1src`, `m2*`, and previously `m3` outside the probes. This is ordinary historical staleness, but it means `REPORT.md` is not a current inventory.
- `m3` had no design/test documentation in the repository, referenced a missing `m3/DESIGN.md`, and had no accepted evidence in `m3/evidence/`; its source files are now absent from the working tree.
- Firefox's pinned source is external to this repository; no decision has been made to import it, submodule it, or keep it external.

## Immediate Findings Requiring Action

- **IMPLEMENTED (investigation):** Pinned Firefox source is verified clean at `878c1c96d85577adc5109424749cafb2035bdb83` (`164.0a1`, requires Rust `1.95.0`); stock 9front release 11952 source is extracted and verified to expect a.out executables and lack `mmap`/`mprotect`/`poll` syscalls.
- **BLOCKED (Rust/9front):** Upstream Rust has no built-in Plan 9 target or `std` PAL; vendored `libc` has no Plan 9 module (full `std` build fails on unresolved `unistd`); only `core`+`alloc` compile host-side to ELF64; 9front loads a.out; no Rust compiler/toolchain exists on stock 9front; no Rust artifact has been linked or executed natively on 9front.
- **BLOCKED / CONFLICT:** Do not continue or commit `m3/`; its source is currently absent and only ignored build artifacts/empty evidence remain. Decide with the user whether to quarantine/restore/remove residue as unrelated work; do not delete without instruction.
- **UNKNOWN:** Re-establish reproducible evidence for M0/M1/M2 claims and correct contradictory status documents. Do not treat prose claims as independently verified tests. No QEMU/9front VM is currently running.
- **BLOCKED:** No full C++ standard library/runtime, complete pthreads layer, graphics/network/security integration, or Firefox Plan 9 build configuration exists yet.
- **Next safe action:** Keep this audit/roadmap as the baseline; resolve the Rust `std`/target + Plan 9 runtime + ELF-to-a.out/native execution question before any Gecko implementation or Mozilla source patch.
