.intel_syntax noprefix
.text
.globl _start, sys4
_start:
	and rsp, -16
	xor ebp, ebp
	call cmain
1:	ud2
	jmp 1b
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
/* returns 1 if R12 is intact across a system call; buf is one byte */
.globl r12_survives
r12_survives:
	push r12
	movabs r12, 0x1122334455667788
	mov rdx, rdi
	mov edi, 51
	mov esi, 1
	mov ecx, 0
	mov r8, -1
	call sys4
	movabs rcx, 0x1122334455667788
	xor eax, eax
	cmp r12, rcx
	sete al
	pop r12
	ret
.section .note.GNU-stack,"",@progbits
