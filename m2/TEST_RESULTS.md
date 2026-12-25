# M2.0: GC page backend (pages.h)

Status: **not yet run on 9front**. SpiderMonkey is not integrated yet.

Linux host emulation, `make test` (30 repeats also passed before the final rebuild):

```
text 5208 data 4 bss 728580 entry 0x200030
ok   1 MiB chunk, 1 MiB aligned
ok   8 threads: shared growth, zeroed, no overlap
ok   decommit releases and rezeroes
ok   too large returns null
M2.0 PASS
```

The harness pre-maps the arena, so brk and segfree behaviour on 9front is untested.

Maps to js/src/gc/Memory.h (firefox 76881a5e): MapAlignedPages -> pages.map,
UnmapPages -> pages.unmap, MarkPagesUnusedHard -> pages.decommit.
Missing: Protect/Unprotect (no mprotect), mapped file content, stack mappings.
