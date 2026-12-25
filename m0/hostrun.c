/* Linux-only harness: maps an a.out as 9front does and emulates two syscalls. */
#define _GNU_SOURCE
#include <endian.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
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

static void trap(int sig, siginfo_t *si, void *v)
{
	greg_t *r = ((ucontext_t*)v)->uc_mcontext.gregs;
	uint64_t *a = (uint64_t*)r[REG_RSP] + 1;
	(void)sig; (void)si;
	if(r[REG_RBP] == 8)
		_exit(a[0] != 0);
	if(r[REG_RBP] != 51)
		_exit(99);
	r[REG_RAX] = write(a[0], (void*)a[1], a[2]);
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
	size_t span = adata + data + bss - 0x200000;
	char *m = mmap((void*)0x200000, span, PROT_READ|PROT_WRITE,
		MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE, -1, 0);
	if(m == MAP_FAILED) return 2;
	rewind(f);
	if(fread(m, 1, text, f) != text || fread((void*)adata, 1, data, f) != data) return 2;
	mprotect(m, text, PROT_READ|PROT_EXEC);

	struct sigaction sa = { .sa_sigaction = trap, .sa_flags = SA_SIGINFO };
	sigaction(SIGSYS, &sa, NULL);
	struct sock_filter code[] = {	/* trap syscalls issued below 4GB */
		BPF_STMT(BPF_LD|BPF_W|BPF_ABS, offsetof(struct seccomp_data, instruction_pointer) + 4),
		BPF_JUMP(BPF_JMP|BPF_JEQ|BPF_K, 0, 0, 1),
		BPF_STMT(BPF_RET|BPF_K, SECCOMP_RET_TRAP),
		BPF_STMT(BPF_RET|BPF_K, SECCOMP_RET_ALLOW),
	};
	struct sock_fprog prog = { 4, code };
	prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
	if(prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog)) return 2;
	static __attribute__((aligned(16))) char stack[1 << 16];
	__asm__ volatile("mov %0, %%rsp; jmp *%1" :: "r"(stack + sizeof stack - 64), "r"(entry));
	__builtin_unreachable();
}
