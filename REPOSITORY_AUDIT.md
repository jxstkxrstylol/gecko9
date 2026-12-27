# Gecko9 Repository Audit

**Audit date:** 2026-12-27  
**Repository root:** `/home/jxstkxrsty/gecko9`  
**Directive read:** `AGENTS.md` (untracked, 1,034 lines, read in full)  
**Scope:** Inspection only. No implementation files were modified, and no cleanup or destructive Git operations were run.

## Verdict

- **CONFIRMED:** The repository does **not** contain Mozilla Firefox, Gecko, SpiderMonkey, NSPR, NSS, Necko, XPCOM, mozglue, the Firefox frontend, or any Mozilla build files.
- **CONFIRMED:** No canonical Firefox revision, Goanna/Firefox source tree, lockfile, submodule, or patch series is pinned in the repository.
- **CONFIRMED:** The committed work is a small freestanding amd64 runtime/toolchain proof of concept (`m0` through `m2d`). It does not yet build or run any Mozilla component.
- **CONFIRMED:** The untracked `m3/` directory contains a custom browser-like stack: QuickJS, a hand-written HTML parser/DOM, CSS engine, layout engine, software renderer, image encoder, HTTP client, and tests. This is a replacement engine, not Firefox, and directly conflicts with `AGENTS.md` §1, §4, and §75. It must not be treated as Gecko9 progress or committed as part of the Firefox port.
- **BLOCKED:** Firefox source inspection and Mozilla API verification cannot be done from this repository because the source is absent.
- **UNKNOWN:** Whether any claimed native M0/M1/M2 test pass has been reproduced under controlled, reproducible conditions. Most evidence is prose in `TEST_RESULTS.md`; one raw serial log exists as an untracked file.

## Git State and Working Tree

**Confirmed by `git status --porcelain=v2 --branch`, `git log`, `git remote -v`, and `git submodule status`:**

- Branch: `master`
- Upstream: `origin/master` at `02486ba20c12109d219a66f4c2bf507633042a71`
- `HEAD`: `a255081dbe61903f227149c0debcdb425f7c406f` (`WIP: M2.3, untested, adds 9front serial driver`)
- Ahead of upstream by 1 commit.
- Remote: `https://github.com/jxstkxrstylol/gecko9.git`
- No tags, no submodules, no staged changes, no tracked working-tree modifications.
- Untracked entries shown by Git:
  - `AGENTS.md` — authoritative project directive, not tracked.
  - `m2d/native.log` — serial-console transcript of an M2.3 run.
  - `m3/` — untracked replacement-browser tree, including source and the untracked built artifact `m3/gecko9m3`.
- Ignored build outputs present on disk: `m0/m0.elf`, `m1src/*.elf`, `m2/hostrun`, `m2/m2a-rebuilt.elf`, `m2b/m2b.elf`, `m2c/m2c.elf`, `m2d/m2d.elf`, `m3/build/`, `m3/gecko9m3.elf`, `tools/__pycache__/`.
- Preserved archive material: `gecko9.zip` and `_.git/`. `Archives changed.txt` states files were renamed inside the zip (`.git` to `_.git`). `_.git/` is present on disk but is not tracked by `git ls-files` and is not listed by `git status`.
- Root binaries `m1`, `m12`, `m13`, plus milestone binaries under `m0/`, `m1src/`, `m2/`, `m2b/`, `m2c/`, and `m2d/` are tracked despite the `.gitignore` rules.

**Safety status:** No untracked or tracked user work was removed or overwritten. The only files added by this audit are the five required audit/planning documents at repository root.

## Directory and Source Inventory

| Path | Tracked? | Observed contents | Assessment |
| :--- | :--- | :--- | :--- |
| `AGENTS.md` | No | Master project directive, 1,034 lines | Authoritative instructions; conflict with `m3/` noted below |
| `README.md` | Yes | Project summary and milestone table | Claims M0/M1/M2.0–M2.2 native PASS; stops before M2.3 and `m3` |
| `REPORT.md` | Yes | Dated 2026-12-24 feasibility report | Useful preliminary investigation; cites Firefox and 9front source revisions not present in the repository |
| `probes/` | Yes | `jit.c`, `seg.c`, `abi.s`, `abimain.c`, `thr.c`, `apesel.c`, `RESULTS.txt` | Kernel/ABI probe sources and captured results |
| `m0/` | Yes | `crt0.s`, `m0.cc`, `plan9.ld`, `elf2aout.py`, `hostrun.c`, `Makefile`, `TEST_RESULTS.md`, binary artifacts | Static ELF-to-a.out proof of concept, static constructors, syscall stub |
| `m1src/` | Yes | `crt0.s`, `rt.h`, `m1.cc`, `m12.cc`, `m13.cc`, `Makefile`, `TEST_RESULTS.md` | Freestanding threads, mutexes, condition variables, emulated TLS, crash notes |
| `m2/` | Yes | `pages.h`, `m2a.cc`, `hostrun.c`, `Makefile`, `TEST_RESULTS.md` | `brk`/`segfree` aligned page allocator prototype |
| `m2b/` | Yes | `start_args.s`, `libc.cc`, `libc.h`, `m2b.cc`, `Makefile`, `TEST_RESULTS.md` | Native `argc`/`argv`, string/memory routines, raw file I/O |
| `m2c/` | Yes | `crt0.s`, `m2c.cc`, `Makefile`, `TEST_RESULTS.md` | Integrated M1 runtime + M2.1 libc + M2.0 allocator |
| `m2d/` | Yes | `format.cc`, `libc23.h`, `m2d.cc`, `Makefile`; untracked `native.log` | Formatted output implementation and tests; native log not tracked |
| `m3/` | No | 84 files, 85,539 lines of source/headers/vendored QuickJS; `src/dom.cc`, `css.cc`, `layout.cc`, `render.cc`, `net.cc`, `qjs.cc`, `runtime.cc`, `tests.cc`; `quickjs/`; `tests/fixture.html`; `tools/fixture_server.py`; empty `evidence/` | **Forbidden custom browser/replacement engine; do not integrate** |
| `tools/p9.py` | Yes | Serial-console daemon/client for `/tmp/opencode/gecko9-vm` | Test harness only; hardcodes external `/tmp` path |
| `gecko9.zip` | Yes | 99-entry earlier snapshot archive | Historical artifact, not Firefox source |
| `qemu.pid` | Yes | Contains `8033` | **Stale**; active QEMU PID observed as `18137` |
| `r` | Yes | Plan 9 rc script copying `/n/f/m0` to `/tmp/m0` | Manual test helper |
| `LICENSE` | Yes | GNU AGPL v3 text | Project license |

### Untracked `m3/` conflict details

**CONFIRMED evidence from file contents:**

- `m3/Makefile:1` describes `m3` as a "freestanding native 9front engine build"; it compiles QuickJS (`quickjs/quickjs.c`, `libregexp.c`, etc.) and M3 C++ sources.
- `m3/quickjs/VERSION` is `2026-06-04`; `m3/quickjs/LICENSE` is MIT.
- `m3/src/dom.h:1` implements a custom HTML parser/DOM; `m3/src/css.h:1` a CSS subset; `m3/src/layout.h:1` a custom layout engine; `m3/src/render.cc:1-2` a custom software renderer using `font8x8.h`.
- `m3/src/qjs.cc:1` integrates QuickJS, not SpiderMonkey.
- `m3/src/net.cc:75-77` rejects `https://` with `"https: not supported (no native TLS in M3)"`.
- `m3/src/runtime.cc:1-5` documents a custom allocator, C-library shims, and "pthread stubs (M3 is single-threaded)".
- `m3/src/runtime_math.cc:5` refers to `m3/DESIGN.md`, which does not exist.
- `m3/evidence/` is empty.
- `/tmp/opencode/gecko9-vm/serial.log` (outside repository, non-versioned) records M3 selftest runs ending in failures; the last recorded failure is `M3 FAIL (framebuffer): fb: render not deterministic` and `M3 RESULT: FAIL`.
- No Mozilla/SpiderMonkey/Gecko component is imported by `m3/`.

**Conclusion:** `m3/` is a separate replacement browser stack. Preserve it untouched, but do not commit, build upon, or present it as Firefox/Gecko9. Moving/quarantining it requires an explicit user decision.

## Mozilla Source and Upstream Identity

- **BLOCKED / CONFIRMED ABSENT:** No `moz.configure`, `moz.build`, `Cargo.toml`, `Cargo.lock`, or Mozilla source directories (`xpcom/`, `mozglue/`, `nsprpub/`, `widget/`, `gfx/`, `toolkit/`, `ipc/`, `security/`, `netwerk/`, `dom/`, `js/` outside the custom `m3`, `media/`, `image/`, `layout/`, `browser/`, `build/`, `third_party/rust/`) exist in the repository.
- **CONFIRMED:** No submodule pins, vendored Mozilla source, or downstream Mozilla patches are present.
- **OBSERVED (documentation only):** `REPORT.md:16-22` claims investigation of:
  - 9front mirror `9space-os/9front`, branch `front`, commit `5f9dfc40f` (2026-12-24).
  - Firefox `mozilla-firefox/firefox`, commit `878c1c96d8`, version `164.0a1`.
- **CONFIRMED inconsistency:** `m2/TEST_RESULTS.md:68` cites a different Firefox commit, `76881a5e`, for `js/src/gc/Memory.h`.
- Because neither Firefox nor 9front source is present, exact revision identity and API claims in `REPORT.md` and `m2/TEST_RESULTS.md` are **not independently verifiable** from this repository.

## Build Scripts and Test Layout

- No top-level `Makefile` or CI configuration.
- Per-component `Makefile`s:
  - `m0/Makefile`: GCC static link, Python `elf2aout.py`, optional host emulation `hostrun`.
  - `m1src/Makefile`: GCC/Clang freestanding C++ binaries `m1`, `m12`, `m13`; host target runs `m0/hostrun`.
  - `m2/Makefile`: Clang++ static `m2a-rebuilt` plus host emulation.
  - `m2b/Makefile`, `m2c/Makefile`, `m2d/Makefile`: Clang++ `-nostdlib -static -no-pie`; convert ELF to a.out via `m0/elf2aout.py`.
  - `m3/Makefile`: Clang/Clang++ freestanding custom M3 stack with QuickJS; also converts via `m0/elf2aout.py`.
- All target builds use custom linker scripts (`plan9.ld`) and fixed absolute addresses. There is no reproducible target VM provisioning script in the repository; `tools/p9.py` assumes an already-running VM under `/tmp/opencode/gecko9-vm`.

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
| M2.3 | Commit `a255081` says "M2.3, untested"; `m2d/native.log` (untracked) contains full serial transcript ending `M2.3 PASS` at line 123; no `m2d/TEST_RESULTS.md`; README stops at M2.2 | **OBSERVED (raw log):** transcript exists and records pass; documentation and commit message are stale/inconsistent. Log is uncommitted. |
| M3 | `m3/` untracked; `/tmp/opencode/gecko9-vm/serial.log` records failing selftests; `m3/evidence/` empty | **CONFIRMED non-compliant replacement stack; BLOCKED as Gecko9 work.** Not a Firefox test. |
| Firefox/Gecko | None | **BLOCKED:** no source, no build, no tests. |

## Host Toolchain and Target Environment

**CONFIRMED by host commands on 2026-12-27:**

- Host OS: Linux Mint, kernel `6.14.0-29-generic`, `x86_64`.
- Compilers/linkers: `gcc`/`g++` 13.3.0, `clang`/`clang++` 18.1.3, `ld.lld` 18.1.3, GNU `ld` 2.42.
- Host build tools: GNU Make 4.3, Python 3.12.3, QEMU 8.2.2.
- Rust: **not installed**; no `rustc`, `cargo`, `rustup`, `~/.cargo`, or `~/.rustup`.
- Native 9front compiler tools: not in PATH (`6c`, `6l`, `6a`, `6ar`, `kenc` absent). Native 9front source/kernel tree is not present in the repository.
- Plan 9port: installed under `/usr/local/plan9` (contains `bin/9`, `9c`, `9l`), not in `PATH`; no repository Makefile uses it. `probes/RESULTS.txt:8` records `pcc -o apesel apesel.c -l9`, and `probes/apesel.c:4` defines `_PLAN9_SOURCE`. It is not used as the target build and is not proof of native 9front compatibility.
- Active target test environment: QEMU 8.2.2 process PID `18137`, `-m 2048 -smp 2`, booting `/tmp/opencode/gecko9-vm/9front-serial.iso`; serial daemon `tools/p9.py` PID `18144`.
  - Boot log identifies `pc64.bootfs: Thu Jul 30 07:08:11 GMT 2026`, fingerprint `0368af54765999c0feb827d1038ac2c575379162`, and boots to a `term%` prompt.
  - The booted ISO SHA-256 is `2adb5da4…6ebc0d6`, different from `/home/jxstkxrsty/9front-11952.amd64.iso` (`ee90b5e8…173fd9`). `/tmp/opencode/iso-check/new-plan9.ini` differs from the stock `plan9.ini` in console/display settings (`console=0`, `mouseport=ps2`, `monitor=vesa`, `vgasize=text`). This is a repacked test boot image, not the stock ISO byte-for-byte.
  - The running VM is a serial/text session; its boot log reports `rio: can't open display: initdisplay: /dev/draw/new: file does not exist: '/dev/draw'`. No graphical target environment is currently running.
  - `qemu.pid` in the repository (`8033`) does not match the active QEMU PID (`18137`).
  - All VM state and logs under `/tmp/opencode/` are outside version control and ephemeral.

## Documentation Discrepancies and Limitations

- `README.md:5-16` claims native PASS for M0, M1.1–M1.3, and M2.0–M2.2, while:
  - `m0/TEST_RESULTS.md:3` says "not yet run on 9front".
  - `m1src/TEST_RESULTS.md:53-57` says M1.3 is not yet run on 9front.
  - `README.md` omits M2.3 even though `m2d/native.log` records `M2.3 PASS`.
- `README.md:3` says "unmodified stock 9front"; the observed active test boot image is repacked with altered `plan9.ini` (serial console). The kernel/userland source is claimed stock in `REPORT.md`, but that source is not present for verification.
- `REPORT.md` cites external source paths that cannot be inspected in this repository, and it cites different Firefox revisions than `m2/TEST_RESULTS.md`.
- `REPORT.md:248` says the only code written is in `probes/`; subsequent commits add `m0`, `m1src`, `m2*`, and untracked `m3` outside the probes. This is an ordinary historical staleness, but it means `REPORT.md` is not a current inventory.
- `m3` has no design/test documentation in the repository, references a missing `m3/DESIGN.md`, and has no accepted evidence in `m3/evidence/`.

## Immediate Findings Requiring Action

- **BLOCKED:** Import/pin actual Mozilla Firefox source and the target 9front source revision before any Mozilla API work.
- **BLOCKED / CONFLICT:** Do not continue or commit `m3/`; decide with the user whether to quarantine it outside the repository or retain it untouched as unrelated work.
- **UNKNOWN:** Re-establish reproducible evidence for M0/M1/M2 claims and correct contradictory status documents. Do not treat prose claims as independently verified tests.
- **BLOCKED:** No Rust toolchain/target, no C++ standard library/runtime, no complete pthreads layer, no graphics/network/security integration, and no Firefox build system integration exist yet.
- **Next safe action:** Keep this audit/roadmap as the baseline, resolve the `m3` conflict, and verify source/toolchain prerequisites before implementing platform code.
