.intel_syntax noprefix
.text
.globl _start, sys4, thread_rfork, note_entry
_start:
	/* 9front enters with [rsp] = argc, rsp+8 = argv[0..argc], 0. */
	mov rdi, [rsp]
	lea rsi, [rsp + 8]
	/* Leave the private Stack segment before the first rfork.  One word
	 * there is private per process and holds the current Thread pointer. */
	lea rax, [rsp - 256]
	and rax, -16
	mov [rip + tls_slot], rax
	lea rsp, [rip + mainstack + 65536]
	and rsp, -16
	xor ebp, ebp
	call cmain
	ud2

/* long sys4(n, a, b, c, d): 9front takes n in RBP and args at 8(SP) */
sys4:
	push rbx
	push rbp
	push r12
	push r13
	push r8
	push rcx
	push rdx
	push rsi
	push 0
	mov rbp, rdi
	syscall
	add rsp, 40
	pop r13
	pop r12
	pop rbp
	pop rbx
	ret

/*
 * long thread_rfork(long flags, void *sp): sp[0] = fn, sp[1] = arg.
 * The child starts on the parent's RSP, which is shared heap memory, so it
 * must not push or call until it has switched. Only R14 and R15 carry over.
 */
thread_rfork:
	push rbx
	push rbp
	push r12
	push r13
	push r14
	push r15
	mov r15, rsi
	push rdi
	push 0
	mov rbp, 19		/* RFORK */
	syscall
	test eax, eax
	jz 1f
	add rsp, 16
	pop r15
	pop r14
	pop r13
	pop r12
	pop rbp
	pop rbx
	ret
1:	mov rsp, r15
	xor ebp, ebp
	mov rdi, [rsp + 8]
	call qword ptr [rsp]
	ud2			/* thread functions never return */

/* 9front enters a note handler with ureg at 8(SP) and the message at 16(SP) */
note_entry:
	mov rdi, [rsp + 16]
	and rsp, -16
	call note_handler
	ud2

.bss
.balign 16
.globl tls_slot
tls_slot:
	.skip 16
mainstack:
	.skip 65536
.section .note.GNU-stack,"",@progbits
