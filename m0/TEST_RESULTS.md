# M0: cross-compiled C++ to Plan 9 a.out

Status: **not yet run on 9front**.

## Linux host emulation (13.3.0, x86_64), `make test`

```
ok   static constructors, in order
ok   virtual call
ok   initialised data
ok   bss is zero
ok   bss is writable
ok   r12 survives a syscall
M0 PASS
```

The harness (hostrun.c) maps the file as sys/src/9/port/sysproc.c does (9front 5f9dfc4)
and emulates only exits and pwrite. It does not zero registers on syscall return,
so the R12 check proves nothing here.

## Stock 9front

Copy the m0 binary over, then: `chmod +x m0; ./m0; echo $status`
Expected: six "ok" lines, "M0 PASS", empty status.

## Limits

GCC, not clang. No libc, libc++, TLS, argv, symbols or threads.
