# M1.1: threads on shared stacks, mutex, join

Status: **not yet run on 9front**.

Linux host emulation, 1 CPU, `make test` (30 repeats of the same program also passed):

```
text 840 data 4 bss 590140 entry 0x200030
ok   threads see the creator's stack
ok   mutex: no lost increments
M1.1 PASS
```

The harness turns rfork into clone and semaphores into futexes, so it checks the
program's logic, not 9front's behaviour. With 1 CPU there is no real parallelism.

Not done: condition variables, TLS, crash handling (a faulting thread leaves the
others waiting), stack reuse, timeouts.

## M1.1 on stock 9front amd64 (VM, 2 CPUs), reported by the user, 2026-12-24

The first M1.1 binary (before the TLS slot was added to crt0.s):

```
2 /dev/sysstat
ok   threads see the creator's stack
ok   mutex: no lost increments
M1.1 PASS
```

## M1.2: condition variables and thread_local

Status: **not yet run on 9front**. Built with clang -femulated-tls (GCC lacks it).
Linux host emulation, 1 CPU, `make test`, plus 30 repeats of m12:

```
ok   threads see the creator's stack
ok   mutex: no lost increments
M1.1 PASS
ok   cond signal: bounded queue
ok   cond broadcast: barrier
ok   thread_local is per thread
M1.2 PASS
```

The harness now runs each thread as a process sharing only the guest image.
Limits: 16 thread_local objects and 4 KiB per thread; no destructors.

## M1.2 on 9front (VM, 2 CPUs), from the user's screenshots, 2026-12-25

One full run passed (four lines), then 20 repeats all printed M1.2 PASS.

## M1.3: a faulting thread ends the whole program

Status: **not yet run on 9front**. Linux host emulation: 100 runs of m13, each
printed "rt: crash:" and ended, with no live processes left (only zombies awaiting reaping). Note delivery, /proc
kill and the pid file are emulated by the harness.
