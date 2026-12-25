.intel_syntax noprefix
.text
.globl _start, sys4
/* 9front enters _start with [rsp] = argc and rsp+8 = argv[0..argc], 0.
 * cmain(int argc, char **argv) uses the System V ABI. */
_start:
	mov rdi, [rsp]
	lea rsi, [rsp+8]
	and rsp, -16
	xor ebp, ebp
	call cmain
1:	ud2
	jmp 1b
/* long sys4(n, a, b, c, d): 9front takes n in RBP and args at 8(SP). */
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
.section .note.GNU-stack,"",@progbits
