/* Linux-only harness: maps an a.out as 9front does and emulates a few syscalls. */
#define _GNU_SOURCE
#include <endian.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <sched.h>
#include <sys/syscall.h>
#include <linux/futex.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <ucontext.h>
#include <unistd.h>

/* rfork(RFPROC|RFMEM) becomes this clone, re-executed by the guest itself. */
/* A process per thread: only the guest image is shared, as with 9front RFMEM. */
#define CFLAGS (CLONE_FILES|SIGCHLD)

static uint64_t notefn;

/* Deliver a fault as 9front does: ureg at 8(SP), message at 16(SP). */
static void fault(int sig, siginfo_t *si, void *v)
{
	static char msg[] = "sys: trap: fault (emulated)";
	greg_t *r = ((ucontext_t*)v)->uc_mcontext.gregs;
	(void)si;
	if(!notefn) _exit(128 + sig);
	uint64_t *sp = (uint64_t*)((r[REG_RSP] - 512) & ~15UL);
	sp[0] = 0; sp[1] = 0; sp[2] = (uint64_t)msg;
	r[REG_RSP] = (uint64_t)sp;
	r[REG_RIP] = notefn;
}

static void trap(int sig, siginfo_t *si, void *v)
{
	greg_t *r = ((ucontext_t*)v)->uc_mcontext.gregs;
	uint64_t *a = (uint64_t*)r[REG_RSP] + 1;
	(void)sig; (void)si;
	int *sem;
	switch(r[REG_RBP]){
	case 8:		/* exits */
		_exit(a[0] != 0);
	case 4: r[REG_RAX] = a[0] >= 1000 ? 0 : close(a[0]); break;
	case 14: {	/* open: only #c/pid and /proc/n/ctl */
		const char *name = (char*)a[0];
		if(strcmp(name, "#c/pid") == 0) r[REG_RAX] = 1000;
		else if(strncmp(name, "/proc/", 6) == 0) r[REG_RAX] = 1000 + atoi(name + 6);
		else r[REG_RAX] = -1;
		break;
	}
	case 28: notefn = a[0]; r[REG_RAX] = 0; break;
	case 29: _exit(1);	/* noted(NDFLT) */
	case 50: {	/* pread of #c/pid */
		char b[16];
		int n = snprintf(b, sizeof b, "%11d ", (int)getpid());
		memcpy((void*)a[1], b, n);
		r[REG_RAX] = n;
		break;
	}
	case 19:	/* rfork: rewind onto the syscall instruction as clone */
		r[REG_RAX] = SYS_clone;
		r[REG_RDI] = CFLAGS;
		r[REG_RSI] = r[REG_RDX] = r[REG_R10] = r[REG_R8] = 0;
		r[REG_RIP] -= 2;
		break;
	case 37:	/* semacquire */
		sem = (int*)a[0];
		for(;;){
			int v = __atomic_load_n(sem, __ATOMIC_SEQ_CST);
			if(v > 0 && __atomic_compare_exchange_n(sem, &v, v-1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
				break;
			if(v <= 0)
				syscall(SYS_futex, sem, FUTEX_WAIT, v, NULL, NULL, 0);
		}
		r[REG_RAX] = 1;
		break;
	case 38:	/* semrelease */
		sem = (int*)a[0];
		__atomic_fetch_add(sem, a[1], __ATOMIC_SEQ_CST);
		syscall(SYS_futex, sem, FUTEX_WAKE, a[1], NULL, NULL, 0);
		r[REG_RAX] = 0;
		break;
	case 24: r[REG_RAX] = 0; break;	/* brk: premapped */
	case 32: r[REG_RAX] = madvise((void*)a[0], a[1], MADV_REMOVE); break;
	case 51:	/* pwrite */
		if(a[0] > 1000){	/* "kill" to /proc/n/ctl */
			kill(a[0] - 1000, SIGKILL);
			r[REG_RAX] = a[2];
			break;
		}
		r[REG_RAX] = write(a[0], (void*)a[1], a[2]);
		break;
	default:
		_exit(99);
	}
}

int main(int argc, char **argv)
{
	FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
	unsigned char h[40];
	if(!f || fread(h, 1, 40, f) != 40) return 2;
	uint32_t *w = (uint32_t*)h;
	size_t text = 40 + be32toh(w[1]), data = be32toh(w[2]), bss = be32toh(w[3]);
	uint64_t entry; memcpy(&entry, h + 32, 8); entry = be64toh(entry);
	uintptr_t adata = (0x200000 + text + 0x1fffff) & ~0x1fffffUL;
	size_t span = adata + data + bss - 0x200000 + (1UL<<30) + (2UL<<20);
	char *m = mmap((void*)0x200000, span, PROT_READ|PROT_WRITE,
		MAP_SHARED|MAP_ANONYMOUS|MAP_NORESERVE|MAP_FIXED_NOREPLACE, -1, 0);
	if(m == MAP_FAILED) return 2;
	rewind(f);
	if(fread(m, 1, text, f) != text || fread((void*)adata, 1, data, f) != data) return 2;
	mprotect(m, text, PROT_READ|PROT_EXEC);

	struct sigaction sa = { .sa_sigaction = trap, .sa_flags = SA_SIGINFO };
	sigaction(SIGSYS, &sa, NULL);
	struct sigaction fa = { .sa_sigaction = fault, .sa_flags = SA_SIGINFO };
	sigaction(SIGSEGV, &fa, NULL);
	sigaction(SIGILL, &fa, NULL);
	struct sock_filter code[] = {	/* trap syscalls issued below 4GB */
		BPF_STMT(BPF_LD|BPF_W|BPF_ABS, offsetof(struct seccomp_data, nr)),
		BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K, SYS_clone, 0, 2),
		BPF_STMT(BPF_LD|BPF_W|BPF_ABS, offsetof(struct seccomp_data, args[0])),
		BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K, CFLAGS, 3, 0),
		BPF_STMT(BPF_LD|BPF_W|BPF_ABS, offsetof(struct seccomp_data, instruction_pointer) + 4),
		BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K, 0, 0, 1),
		BPF_STMT(BPF_RET|BPF_K, SECCOMP_RET_TRAP),
		BPF_STMT(BPF_RET|BPF_K, SECCOMP_RET_ALLOW),
	};
	struct sock_fprog prog = { sizeof code / sizeof code[0], code };
	prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
	if(prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog)) return 2;
	static __attribute__((aligned(16))) char stack[1 << 16];
	__asm__ volatile("mov %0, %%rsp; jmp *%1" :: "r"(stack + sizeof stack - 64), "r"(entry));
	__builtin_unreachable();
}
