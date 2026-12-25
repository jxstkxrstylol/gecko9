/* regs(uvlong out[5]): which registers survive sleep(0)? RARG is BP. */
TEXT	regs(SB), $32
	MOVQ	RARG, 24(SP)
	MOVQ	$0x1111, BX
	MOVQ	$0x2222, R12
	MOVQ	$0x3333, R13
	MOVQ	$0x4444, R14
	MOVQ	$0x5555, R15
	MOVQ	$0, 8(SP)	/* sleep(0): first argument */
	MOVQ	$17, RARG	/* SLEEP */
	SYSCALL
	MOVQ	24(SP), AX
	MOVQ	BX, 0(AX)
	MOVQ	R12, 8(AX)
	MOVQ	R13, 16(AX)
	MOVQ	R14, 24(AX)
	MOVQ	R15, 32(AX)
	RET

/* wrfsbase %rax: how an x86-64 TLS base would be set without a syscall */
TEXT	setfs(SB), $0
	MOVQ	$0, AX
	BYTE	$0xF3; BYTE $0x48; BYTE $0x0F; BYTE $0xAE; BYTE $0xD0
	RET
