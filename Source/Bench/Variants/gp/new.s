	.file	"tfsjson.c"
	.text
	.section	.text.unlikely.tfsjson_suspend,"ax",@progbits
	.type	tfsjson_suspend, @function
tfsjson_suspend:
.LFB6453:
	.cfi_startproc
	sall	$27, %esi
	movq	%rdi, %rax
	movl	12(%rdi), %edi
	sall	$30, %r8d
	subl	(%rax), %edx
	orl	%r8d, %esi
	salq	$32, %rcx
	andl	$-2013265921, %edi
	orq	%rcx, %rdx
	orl	%edi, %esi
	movq	%rdx, 24(%rax)
	movl	%esi, 12(%rax)
	movl	$1, %eax
	ret
	.cfi_endproc
.LFE6453:
	.size	tfsjson_suspend, .-tfsjson_suspend
	.section	.text.tfsjson_compare_append,"ax",@progbits
	.p2align 4
	.type	tfsjson_compare_append, @function
tfsjson_compare_append:
.LFB6502:
	.cfi_startproc
	endbr64
	testl	%edx, %edx
	je	.L2
	movq	(%rdi), %rcx
	movl	%edx, %edx
	addq	%rsi, %rdx
	testq	%rcx, %rcx
	je	.L2
.L7:
	movzbl	(%rcx), %eax
	testb	%al, %al
	je	.L5
	cmpb	(%rsi), %al
	je	.L13
.L5:
	movq	$0, (%rdi)
.L2:
	ret
	.p2align 4,,10
	.p2align 3
.L13:
	addq	$1, %rcx
	addq	$1, %rsi
	movq	%rcx, (%rdi)
	cmpq	%rdx, %rsi
	jne	.L7
	ret
	.cfi_endproc
.LFE6502:
	.size	tfsjson_compare_append, .-tfsjson_compare_append
	.section	.text.tfsjson_divide,"ax",@progbits
	.p2align 4
	.type	tfsjson_divide, @function
tfsjson_divide:
.LFB6510:
	.cfi_startproc
	movq	%rdx, %r9
	movl	%esi, %ecx
	leaq	tfsjson_powers(%rip), %rdx
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movsd	(%rdx,%rcx,8), %xmm1
	movq	%rdi, %rax
	testq	%rdi, %rdi
	js	.L15
	pxor	%xmm0, %xmm0
	cvtsi2sdq	%rdi, %xmm0
.L16:
	divsd	%xmm1, %xmm0
	movq	%rax, %rbx
	shrq	$53, %rbx
	movsd	%xmm0, (%r9)
	je	.L17
	movq	%xmm0, %rdi
	movl	$1075, %ecx
	xorl	%r8d, %r8d
	movq	%rdi, %rdx
	subl	%esi, %ecx
	shrq	$52, %rdx
	subl	%edx, %ecx
	js	.L14
	salq	%cl, %rax
	xorl	%edx, %edx
	cmpl	$64, %ecx
	movl	%esi, %ecx
	cmovl	%rax, %rdx
	movl	$1, %eax
	salq	%cl, %rax
	testq	%rax, %rax
	js	.L20
	pxor	%xmm0, %xmm0
	cvtsi2sdq	%rax, %xmm0
.L21:
	divsd	%xmm0, %xmm1
	movabsq	$4503599627370495, %rsi
	andq	%rdi, %rsi
	movq	%rsi, %rcx
	btsq	$52, %rcx
	cvttsd2siq	%xmm1, %rax
	imulq	%rax, %rcx
	subq	%rcx, %rdx
	jns	.L30
	xorl	%r8d, %r8d
	testq	%rsi, %rsi
	jne	.L30
.L14:
	movl	%r8d, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L30:
	.cfi_restore_state
	movq	%rdi, %r10
	leaq	(%rdx,%rdx), %r8
	andl	$1, %r10d
	leaq	(%r8,%r10), %rcx
	cmpq	%rcx, %rax
	jge	.L23
	movq	%rax, %rbx
	movq	%rdx, %rsi
	leaq	1(%rdi), %rcx
	negq	%rbx
	subq	%rax, %rsi
	addq	%rbx, %rbx
	addq	%rsi, %rsi
	.p2align 4,,10
	.p2align 3
.L24:
	movq	%rcx, %r10
	movq	%rsi, %r8
	movq	%rcx, %rdi
	subq	%rax, %rdx
	andl	$1, %r10d
	addq	$1, %rcx
	addq	%rbx, %rsi
	leaq	(%r8,%r10), %r11
	cmpq	%rax, %r11
	jg	.L24
.L23:
	movq	%rax, %r11
	subq	%r10, %r8
	negq	%r11
	cmpq	%r11, %r8
	jge	.L25
	leaq	(%rax,%rax), %r8
	addq	%rdx, %rax
	leaq	-1(%rdi), %rcx
	addq	%rax, %rax
	.p2align 4,,10
	.p2align 3
.L26:
	movq	%rcx, %rsi
	movq	%rax, %rdx
	movq	%rcx, %rdi
	addq	%r8, %rax
	andl	$1, %esi
	subq	$1, %rcx
	subq	%rsi, %rdx
	cmpq	%r11, %rdx
	jl	.L26
.L25:
	movq	%rdi, (%r9)
.L17:
	movl	$1, %r8d
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	movl	%r8d, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L15:
	.cfi_restore_state
	movq	%rdi, %rdx
	movq	%rdi, %rcx
	pxor	%xmm0, %xmm0
	shrq	%rdx
	andl	$1, %ecx
	orq	%rcx, %rdx
	cvtsi2sdq	%rdx, %xmm0
	addsd	%xmm0, %xmm0
	jmp	.L16
	.p2align 4,,10
	.p2align 3
.L20:
	movq	%rax, %rcx
	andl	$1, %eax
	pxor	%xmm0, %xmm0
	shrq	%rcx
	orq	%rax, %rcx
	cvtsi2sdq	%rcx, %xmm0
	addsd	%xmm0, %xmm0
	jmp	.L21
	.cfi_endproc
.LFE6510:
	.size	tfsjson_divide, .-tfsjson_divide
	.section	.text.tfsjson_find_in_64,"ax",@progbits
	.p2align 4
	.type	tfsjson_find_in_64, @function
tfsjson_find_in_64:
.LFB6456:
	.cfi_startproc
	movd	%esi, %xmm0
	punpcklbw	%xmm0, %xmm0
	punpcklwd	%xmm0, %xmm0
	pshufd	$0, %xmm0, %xmm0
	movdqa	%xmm0, %xmm3
	movdqa	%xmm0, %xmm2
	movdqa	%xmm0, %xmm1
	pcmpeqb	16(%rdi), %xmm3
	pcmpeqb	32(%rdi), %xmm2
	pcmpeqb	(%rdi), %xmm1
	pcmpeqb	48(%rdi), %xmm0
	pmovmskb	%xmm3, %eax
	pmovmskb	%xmm2, %edx
	salq	$32, %rdx
	salq	$16, %rax
	orq	%rdx, %rax
	pmovmskb	%xmm1, %edx
	orq	%rdx, %rax
	pmovmskb	%xmm0, %edx
	salq	$48, %rdx
	orq	%rdx, %rax
	ret
	.cfi_endproc
.LFE6456:
	.size	tfsjson_find_in_64, .-tfsjson_find_in_64
	.section	.text.tfsjson_skip_spaces,"ax",@progbits
	.p2align 4
	.type	tfsjson_skip_spaces, @function
tfsjson_skip_spaces:
.LFB6451:
	.cfi_startproc
	movq	%rdi, %rax
	cmpq	%rsi, %rdi
	jnb	.L39
	cmpb	$32, (%rdi)
	ja	.L39
	movq	%rsi, %rdx
	subq	%rdi, %rdx
	cmpq	$15, %rdx
	jle	.L40
	movdqa	.LC0(%rip), %xmm6
	movdqa	.LC1(%rip), %xmm5
	movdqa	.LC2(%rip), %xmm4
	movdqa	.LC3(%rip), %xmm3
	jmp	.L42
	.p2align 4,,10
	.p2align 3
.L41:
	addq	$16, %rax
	movq	%rsi, %rdx
	subq	%rax, %rdx
	cmpq	$15, %rdx
	jle	.L47
.L42:
	movdqu	(%rax), %xmm0
	movdqa	%xmm6, %xmm1
	movdqa	%xmm5, %xmm2
	pcmpeqb	%xmm0, %xmm2
	pcmpeqb	%xmm0, %xmm1
	por	%xmm2, %xmm1
	movdqa	%xmm4, %xmm2
	pcmpeqb	%xmm0, %xmm2
	pcmpeqb	%xmm3, %xmm0
	por	%xmm2, %xmm0
	por	%xmm1, %xmm0
	pmovmskb	%xmm0, %edx
	cmpl	$65535, %edx
	je	.L41
	xorl	$65535, %edx
	rep bsfl	%edx, %edx
	addq	%rdx, %rax
	ret
	.p2align 4,,10
	.p2align 3
.L47:
	cmpq	%rsi, %rax
	jnb	.L48
.L40:
	movabsq	$4294977024, %rcx
	jmp	.L43
	.p2align 4,,10
	.p2align 3
.L50:
	btq	%rdx, %rcx
	jnc	.L39
	addq	$1, %rax
	cmpq	%rax, %rsi
	je	.L49
.L43:
	movzbl	(%rax), %edx
	cmpb	$32, %dl
	jbe	.L50
.L39:
	ret
	.p2align 4,,10
	.p2align 3
.L49:
	ret
.L48:
	ret
	.cfi_endproc
.LFE6451:
	.size	tfsjson_skip_spaces, .-tfsjson_skip_spaces
	.section	.text.tfsjson_string_end,"ax",@progbits
	.p2align 4
	.type	tfsjson_string_end, @function
tfsjson_string_end:
.LFB6457:
	.cfi_startproc
	movq	(%rdi), %rax
	movdqa	.LC4(%rip), %xmm3
	movdqa	.LC5(%rip), %xmm2
	.p2align 4,,10
	.p2align 3
.L52:
	movq	%rsi, %rcx
	subq	%rax, %rcx
	cmpq	$15, %rcx
	jle	.L57
	movdqu	(%rax), %xmm1
	movdqu	(%rax), %xmm0
	pcmpeqb	%xmm3, %xmm1
	pcmpeqb	%xmm2, %xmm0
	por	%xmm1, %xmm0
	pmovmskb	%xmm0, %ecx
	testl	%ecx, %ecx
	je	.L53
	rep bsfl	%ecx, %ecx
	addq	%rcx, %rax
.L57:
	cmpq	%rsi, %rax
	jb	.L54
	jmp	.L55
	.p2align 4,,10
	.p2align 3
.L69:
	cmpb	$92, %cl
	je	.L55
	addq	$1, %rax
	cmpq	%rax, %rsi
	je	.L58
.L54:
	movzbl	(%rax), %ecx
	cmpb	$34, %cl
	jne	.L69
.L55:
	movq	%rax, (%rdi)
	cmpq	%rax, %rsi
	je	.L61
	cmpb	$34, (%rax)
	je	.L64
	movq	%rsi, %rcx
	orl	$1, (%rdx)
	subq	%rax, %rcx
	cmpq	$1, %rcx
	jle	.L61
	addq	$2, %rax
	jmp	.L52
	.p2align 4,,10
	.p2align 3
.L53:
	addq	$16, %rax
	jmp	.L52
	.p2align 4,,10
	.p2align 3
.L58:
	movq	%rsi, (%rdi)
.L61:
	xorl	%eax, %eax
	ret
.L64:
	movl	$1, %eax
	ret
	.cfi_endproc
.LFE6457:
	.size	tfsjson_string_end, .-tfsjson_string_end
	.section	.rodata.str1.1,"aMS",@progbits,1
.LC6:
	.string	"true"
.LC7:
	.string	"null"
.LC8:
	.string	"false"
	.section	.text.unlikely.tfsjson_value_generic,"ax",@progbits
.LCOLDB9:
	.section	.text.tfsjson_value_generic,"ax",@progbits
.LHOTB9:
	.p2align 4
	.type	tfsjson_value_generic, @function
tfsjson_value_generic:
.LFB6487:
	.cfi_startproc
	pushq	%r15
	.cfi_def_cfa_offset 16
	.cfi_offset 15, -16
	movq	%rdi, %r9
	xorl	%edx, %edx
	pushq	%r14
	.cfi_def_cfa_offset 24
	.cfi_offset 14, -24
	pushq	%r13
	.cfi_def_cfa_offset 32
	.cfi_offset 13, -32
	pushq	%r12
	.cfi_def_cfa_offset 40
	.cfi_offset 12, -40
	pushq	%rbp
	.cfi_def_cfa_offset 48
	.cfi_offset 6, -48
	pushq	%rbx
	.cfi_def_cfa_offset 56
	.cfi_offset 3, -56
	movq	%rsi, %rbx
	subq	$56, %rsp
	.cfi_def_cfa_offset 112
	movl	8(%rdi), %esi
	movq	(%rdi), %r8
	movq	%fs:40, %rax
	movq	%rax, 40(%rsp)
	xorl	%eax, %eax
	movq	24(%rdi), %rax
	movl	12(%rdi), %r10d
	movq	%rsi, %r11
	movq	%r8, 32(%rsp)
	addq	%r8, %rsi
	cmpl	%eax, %r11d
	jb	.L71
	movl	%eax, %eax
	addq	%r8, %rax
	testl	$939524096, %r10d
	cmovne	%rax, %rdx
.L71:
	movl	%r10d, %eax
	movl	%r10d, %ecx
	shrl	$30, %eax
	andl	$134217721, %ecx
	andl	$1, %eax
	movl	%eax, 28(%rsp)
	cmpl	$1, %ecx
	jne	.L106
	movzbl	(%r8), %ecx
	leaq	types.4(%rip), %rbp
	movzbl	0(%rbp,%rcx), %ebp
	movq	%rcx, %rdi
	movl	%ebp, %ecx
	cmpb	$3, %bpl
	je	.L73
	ja	.L74
	subl	$1, %ecx
	cmpb	$1, %cl
	ja	.L75
.L106:
	movl	$-1, %eax
.L70:
	movq	40(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L137
	addq	$56, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L74:
	.cfi_restore_state
	subl	$5, %ecx
	cmpb	$1, %cl
	ja	.L75
	leaq	.LC6(%rip), %rdx
	cmpb	$116, %dil
	je	.L81
	leaq	.LC8(%rip), %rdx
	cmpb	$102, %dil
	je	.L81
	movl	$110, %edi
	leaq	.LC7(%rip), %rdx
.L81:
	movq	%r8, %rcx
	jmp	.L82
	.p2align 4,,10
	.p2align 3
.L139:
	cmpb	%dil, (%rcx)
	jne	.L106
	movzbl	1(%rdx), %edi
	addq	$1, %rdx
	addq	$1, %rcx
	testb	%dil, %dil
	je	.L138
.L82:
	cmpq	%rcx, %rsi
	jne	.L139
	movl	$1, %eax
	jmp	.L70
	.p2align 4,,10
	.p2align 3
.L73:
	testq	%rdx, %rdx
	leaq	1(%r8), %r12
	leaq	32(%rsp), %rdi
	cmove	%r12, %rdx
	movq	%rdx, 32(%rsp)
	leaq	28(%rsp), %rdx
	call	tfsjson_string_end
	testl	%eax, %eax
	je	.L129
	movq	32(%rsp), %rcx
	movq	%r12, (%rbx)
	movq	%rcx, %rax
	addq	$1, %rcx
	subq	%r8, %rax
	movq	%rcx, %rdx
	subl	$1, %eax
	subq	%r8, %rdx
	movl	%eax, 8(%rbx)
	movl	28(%rsp), %eax
	subl	%edx, %r11d
.L80:
	addl	%ebp, %ebp
	andl	$4, %r10d
	orl	%eax, %ebp
	orl	$2, %r10d
	xorl	%eax, %eax
	movl	%ebp, 12(%rbx)
	movl	%r11d, 8(%r9)
	movq	%rcx, (%r9)
	movl	%r10d, 12(%r9)
	jmp	.L70
	.p2align 4,,10
	.p2align 3
.L75:
	testq	%rdx, %rdx
	je	.L83
	movq	%rdx, 32(%rsp)
	xorl	%r14d, %r14d
	xorl	%edi, %edi
.L84:
	cmpq	%rsi, %rdx
	jnb	.L86
	movabsq	$288230376218853357, %r12
	xorl	%r15d, %r15d
	jmp	.L91
	.p2align 4,,10
	.p2align 3
.L110:
	movl	%ecx, %r15d
	movq	%rdx, %r13
.L91:
	movzbl	(%rdx), %ecx
	subl	$43, %ecx
	cmpb	$58, %cl
	ja	.L93
	btq	%rcx, %r12
	setc	%cl
	testb	%cl, %cl
	je	.L93
	addq	$1, %rdx
	cmpq	%rsi, %rdx
	jne	.L110
	movq	%rdx, 32(%rsp)
.L87:
	testb	$1, 16(%r9)
	je	.L130
.L96:
	movq	32(%rsp), %rcx
	movq	%rdx, %rsi
	movq	%r8, (%rbx)
	subq	%r8, %rsi
	movq	%rcx, %r12
	movl	%esi, 8(%rbx)
	subq	%r8, %r12
	subl	%r12d, %r11d
	cmpq	%rdx, %rdi
	sete	%r8b
	cmpl	$4, %ebp
	sete	%dil
	testb	%dil, %r8b
	je	.L80
	cmpl	$16, %esi
	ja	.L80
	movl	$16, %eax
	testq	%r14, %r14
	je	.L80
	subq	%r14, %rdx
	leal	1(%rdx), %eax
	sall	$4, %eax
	jmp	.L80
	.p2align 4,,10
	.p2align 3
.L83:
	leaq	1(%r8), %r14
	xorl	%r15d, %r15d
	movq	%r14, 32(%rsp)
	movq	%r14, %rdi
	cmpq	%rsi, %r14
	jnb	.L140
	movq	%r14, 8(%rsp)
	jmp	.L85
	.p2align 4,,10
	.p2align 3
.L108:
	movq	%r12, %rdi
.L85:
	movzbl	(%rdi), %ecx
	movl	%ecx, %r14d
	subl	$48, %ecx
	cmpl	$9, %ecx
	jbe	.L88
	cmpb	$46, %r14b
	jne	.L133
	testq	%rdx, %rdx
	jne	.L133
	movq	%rdi, %rdx
.L88:
	leaq	1(%rdi), %r12
	movl	$1, %r15d
	cmpq	%rsi, %r12
	jne	.L108
	movq	%rdx, %r14
	movq	%rsi, 32(%rsp)
	movq	%rsi, %rdx
	movq	%rsi, %rdi
	jmp	.L87
	.p2align 4,,10
	.p2align 3
.L93:
	testb	%r15b, %r15b
	je	.L86
	movq	%r13, 32(%rsp)
.L86:
	cmpq	%rdx, %rsi
	jne	.L96
	jmp	.L87
	.p2align 4,,10
	.p2align 3
.L138:
	movq	%rcx, %rdx
	movq	%r8, (%rbx)
	subq	%r8, %rdx
	movl	%edx, 8(%rbx)
	subl	%edx, %r11d
	jmp	.L80
	.p2align 4,,10
	.p2align 3
.L133:
	movq	8(%rsp), %r14
	testb	%r15b, %r15b
	je	.L111
	movq	%r12, 32(%rsp)
.L92:
	movq	%rdx, %r14
	movq	%r12, %rdx
	jmp	.L84
.L111:
	movq	%r14, %r12
	jmp	.L92
.L140:
	xorl	%r14d, %r14d
	movq	%rdi, %rdx
	jmp	.L86
.L137:
	call	__stack_chk_fail@PLT
	.cfi_endproc
	.section	.text.unlikely.tfsjson_value_generic
	.cfi_startproc
	.type	tfsjson_value_generic.cold, @function
tfsjson_value_generic.cold:
.LFSB6487:
.L130:
	.cfi_def_cfa_offset 112
	.cfi_offset 3, -56
	.cfi_offset 6, -48
	.cfi_offset 12, -40
	.cfi_offset 13, -32
	.cfi_offset 14, -24
	.cfi_offset 15, -16
	movq	40(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L136
	xorl	%r8d, %r8d
	xorl	%ecx, %ecx
.L135:
	addq	$56, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	movl	$1, %esi
	movq	%r9, %rdi
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	jmp	tfsjson_suspend
.L129:
	.cfi_restore_state
	movq	40(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L136
	movl	28(%rsp), %r8d
	movq	32(%rsp), %rdx
	xorl	%ecx, %ecx
	jmp	.L135
.L136:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6487:
	.section	.text.tfsjson_value_generic
	.size	tfsjson_value_generic, .-tfsjson_value_generic
	.section	.text.unlikely.tfsjson_value_generic
	.size	tfsjson_value_generic.cold, .-tfsjson_value_generic.cold
.LCOLDE9:
	.section	.text.tfsjson_value_generic
.LHOTE9:
	.section	.text.tfsjson_decode_u.part.0,"ax",@progbits
	.p2align 4
	.type	tfsjson_decode_u.part.0, @function
tfsjson_decode_u.part.0:
.LFB6518:
	.cfi_startproc
	leaq	2(%rdi), %rcx
	xorl	%eax, %eax
	addq	$6, %rdi
.L146:
	movsbl	(%rcx), %edx
	salq	$4, %rax
	leal	-48(%rdx), %esi
	cmpb	$9, %sil
	ja	.L142
	subl	$48, %edx
	movslq	%edx, %rdx
	orq	%rdx, %rax
.L143:
	addq	$1, %rcx
	cmpq	%rdi, %rcx
	jne	.L146
	ret
	.p2align 4,,10
	.p2align 3
.L142:
	leal	-65(%rdx), %esi
	cmpb	$5, %sil
	ja	.L144
	subl	$55, %edx
	movslq	%edx, %rdx
	orq	%rdx, %rax
	jmp	.L143
	.p2align 4,,10
	.p2align 3
.L144:
	leal	-97(%rdx), %esi
	cmpb	$5, %sil
	ja	.L147
	subl	$87, %edx
	movslq	%edx, %rdx
	orq	%rdx, %rax
	jmp	.L143
	.p2align 4,,10
	.p2align 3
.L147:
	movq	$-1, %rax
	ret
	.cfi_endproc
.LFE6518:
	.size	tfsjson_decode_u.part.0, .-tfsjson_decode_u.part.0
	.section	.text.tfsjson_copy,"ax",@progbits
	.p2align 4
	.type	tfsjson_copy, @function
tfsjson_copy:
.LFB6496:
	.cfi_startproc
	leal	-16(%rdx), %eax
	cmpl	$48, %eax
	jbe	.L157
	cmpl	$64, %edx
	ja	.L158
	cmpl	$3, %edx
	ja	.L159
	testl	%edx, %edx
	je	.L149
	movzbl	(%rsi), %eax
	movb	%al, (%rdi)
	movl	%edx, %eax
	shrl	%eax
	movzbl	(%rsi,%rax), %ecx
	movb	%cl, (%rdi,%rax)
	leal	-1(%rdx), %eax
	movzbl	(%rsi,%rax), %edx
	movb	%dl, (%rdi,%rax)
.L149:
	ret
	.p2align 4,,10
	.p2align 3
.L157:
	movl	$16, %ecx
	movl	$32, %edx
	movdqu	(%rsi), %xmm3
	movdqu	(%rsi,%rax), %xmm0
	cmpl	%ecx, %eax
	cmovbe	%rax, %rcx
	cmpl	%edx, %eax
	cmovbe	%rax, %rdx
	movdqu	(%rsi,%rcx), %xmm2
	movdqu	(%rsi,%rdx), %xmm1
	movups	%xmm3, (%rdi)
	movups	%xmm2, (%rdi,%rcx)
	movups	%xmm1, (%rdi,%rdx)
	movups	%xmm0, (%rdi,%rax)
	ret
	.p2align 4,,10
	.p2align 3
.L159:
	movl	(%rsi), %eax
	movl	%eax, (%rdi)
	movl	%edx, %eax
	subl	$4, %edx
	shrl	$3, %eax
	sall	$2, %eax
	movl	(%rsi,%rax), %ecx
	movl	%ecx, (%rdi,%rax)
	movq	%rdx, %rcx
	subq	%rax, %rcx
	movl	(%rsi,%rcx), %eax
	movl	%eax, (%rdi,%rcx)
	movl	(%rsi,%rdx), %eax
	movl	%eax, (%rdi,%rdx)
	ret
	.p2align 4,,10
	.p2align 3
.L158:
	movl	%edx, %edx
	jmp	memcpy@PLT
	.cfi_endproc
.LFE6496:
	.size	tfsjson_copy, .-tfsjson_copy
	.section	.text.tfsjson_buffer_append,"ax",@progbits
	.p2align 4
	.type	tfsjson_buffer_append, @function
tfsjson_buffer_append:
.LFB6497:
	.cfi_startproc
	endbr64
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movl	%edx, %ebp
	pushq	%rbx
	.cfi_def_cfa_offset 24
	.cfi_offset 3, -24
	movq	%rdi, %rbx
	subq	$8, %rsp
	.cfi_def_cfa_offset 32
	movl	12(%rdi), %edi
	movl	8(%rbx), %edx
	cmpl	%edx, %edi
	jb	.L163
	addl	%edi, %ebp
	movl	%ebp, 12(%rbx)
	addq	$8, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 24
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%rbp
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L163:
	.cfi_restore_state
	subl	%edi, %edx
	cmpl	%ebp, %edx
	cmova	%ebp, %edx
	addq	(%rbx), %rdi
	call	tfsjson_copy
	movl	12(%rbx), %edi
	addl	%edi, %ebp
	movl	%ebp, 12(%rbx)
	addq	$8, %rsp
	.cfi_def_cfa_offset 24
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%rbp
	.cfi_def_cfa_offset 8
	ret
	.cfi_endproc
.LFE6497:
	.size	tfsjson_buffer_append, .-tfsjson_buffer_append
	.section	.text.unlikely.tfsjson_value_avx2.constprop.0,"ax",@progbits
.LCOLDB12:
	.section	.text.tfsjson_value_avx2.constprop.0,"ax",@progbits
.LHOTB12:
	.p2align 4
	.type	tfsjson_value_avx2.constprop.0, @function
tfsjson_value_avx2.constprop.0:
.LFB6521:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movl	$92, %eax
	movq	%rdi, %r11
	movq	%rsi, %r10
	vmovd	%eax, %xmm3
	movl	$34, %eax
	xorl	%r8d, %r8d
	xorl	%r9d, %r9d
	vmovd	%eax, %xmm2
	vpbroadcastb	%xmm3, %ymm3
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%r15
	vpbroadcastb	%xmm2, %ymm2
	pushq	%r14
	pushq	%r13
	.cfi_offset 15, -24
	.cfi_offset 14, -32
	.cfi_offset 13, -40
	movabsq	$-6148914691236517206, %r13
	pushq	%r12
	pushq	%rbx
	andq	$-32, %rsp
	subq	$32, %rsp
	.cfi_offset 12, -48
	.cfi_offset 3, -56
	movq	(%rdi), %r14
	movl	8(%rdi), %r12d
	leaq	1(%r14), %r15
	movl	%r12d, 28(%rsp)
	addq	%r14, %r12
	movq	%r15, %rdi
	jmp	.L170
	.p2align 4,,10
	.p2align 3
.L166:
	orq	%rax, %r9
	addq	$64, %rdi
	movq	%r12, %rax
	subq	%rdi, %rax
	cmpq	$63, %rax
	jle	.L178
.L170:
	vpcmpeqb	32(%rdi), %ymm3, %ymm1
	vpcmpeqb	(%rdi), %ymm3, %ymm0
	vpmovmskb	%ymm1, %eax
	vpcmpeqb	32(%rdi), %ymm2, %ymm1
	vpmovmskb	%ymm0, %edx
	vpcmpeqb	(%rdi), %ymm2, %ymm0
	salq	$32, %rax
	orq	%rdx, %rax
	vpmovmskb	%ymm1, %esi
	movq	%rax, %rcx
	vpmovmskb	%ymm0, %edx
	salq	$32, %rsi
	orq	%rdx, %rsi
	leaq	(%rax,%rax), %rdx
	orq	%r8, %rdx
	testq	%rdx, %rax
	je	.L165
	andn	%rax, %r8, %rdx
	leaq	(%rdx,%rdx), %rcx
	orq	%rax, %r8
	orq	%r13, %rcx
	subq	%rdx, %rcx
	movq	%r8, %rdx
	xorq	%r13, %rcx
	xorq	%rcx, %rdx
	andq	%rax, %rcx
.L165:
	movq	%rcx, %r8
	andn	%rsi, %rdx, %rbx
	shrq	$63, %r8
	andn	%rsi, %rdx, %rdx
	je	.L166
	xorl	%edx, %edx
	movq	%r15, (%r10)
	tzcntq	%rbx, %rdx
	blsmsk	%rbx, %rbx
	andq	%rax, %rbx
	xorl	%eax, %eax
	addq	%rdi, %rdx
	movq	%rdx, %rcx
	subq	%r14, %rcx
	subl	$1, %ecx
	orq	%r9, %rbx
	setne	%al
	movl	%ecx, 8(%r10)
	addl	$6, %eax
	movl	%eax, 12(%r10)
	testb	$1, 20(%r11)
	je	.L168
	xorl	%eax, %eax
	cmpl	$61, %ecx
	setbe	%al
	movl	%eax, 40(%r11)
.L168:
	leaq	1(%rdx), %rax
	movl	28(%rsp), %edx
	movl	$2, 12(%r11)
	movq	%rax, %rcx
	movq	%rax, (%r11)
	xorl	%eax, %eax
	subq	%r14, %rcx
	subl	%ecx, %edx
	movl	%edx, 8(%r11)
	vzeroupper
	leaq	-40(%rbp), %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
	.section	.text.unlikely.tfsjson_value_avx2.constprop.0
	.cfi_startproc
	.type	tfsjson_value_avx2.constprop.0.cold, @function
tfsjson_value_avx2.constprop.0.cold:
.LFSB6521:
.L178:
	.cfi_def_cfa 6, 16
	.cfi_offset 3, -56
	.cfi_offset 6, -16
	.cfi_offset 12, -48
	.cfi_offset 13, -40
	.cfi_offset 14, -32
	.cfi_offset 15, -24
	xorl	%r8d, %r8d
	testq	%r9, %r9
	movl	$1, %esi
	setne	%r8b
	sarq	$63, %rcx
	leaq	(%rdi,%rcx), %rdx
	xorl	%ecx, %ecx
	movq	%r11, %rdi
	call	tfsjson_suspend
	movq	%r10, %rsi
	movq	%r11, %rdi
	vzeroupper
	leaq	-40(%rbp), %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	.cfi_def_cfa 7, 8
	jmp	tfsjson_value_generic
	.cfi_endproc
.LFE6521:
	.section	.text.tfsjson_value_avx2.constprop.0
	.size	tfsjson_value_avx2.constprop.0, .-tfsjson_value_avx2.constprop.0
	.section	.text.unlikely.tfsjson_value_avx2.constprop.0
	.size	tfsjson_value_avx2.constprop.0.cold, .-tfsjson_value_avx2.constprop.0.cold
.LCOLDE12:
	.section	.text.tfsjson_value_avx2.constprop.0
.LHOTE12:
	.section	.text.tfsjson_decode_escape,"ax",@progbits
	.p2align 4
	.type	tfsjson_decode_escape, @function
tfsjson_decode_escape:
.LFB6494:
	.cfi_startproc
	movl	$2, (%rcx)
	movq	%rdx, %r9
	movzbl	1(%rdi), %edx
	movq	%rcx, %r10
	leaq	tfsjson_escapes(%rip), %rcx
	movzbl	(%rcx,%rdx), %eax
	movb	%al, (%r9)
	testb	%al, %al
	jne	.L199
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movq	%rdi, %r8
	movzbl	(%rdi), %ebx
	movl	%esi, %r11d
	cmpl	$5, %esi
	jbe	.L184
	cmpb	$92, %bl
	jne	.L184
	cmpb	$117, 1(%rdi)
	jne	.L184
	call	tfsjson_decode_u.part.0
	movq	%rax, %rdx
	testq	%rax, %rax
	js	.L184
	leaq	-55296(%rax), %rbx
	movl	$6, (%r10)
	cmpq	$2047, %rbx
	ja	.L187
	cmpq	$56319, %rax
	jg	.L195
	leal	-6(%r11), %eax
	leaq	6(%r8), %rdi
	cmpl	$5, %eax
	jbe	.L195
	cmpb	$92, 6(%r8)
	jne	.L195
	cmpb	$117, 7(%r8)
	jne	.L195
	call	tfsjson_decode_u.part.0
	subq	$56320, %rax
	cmpq	$1023, %rax
	ja	.L195
	salq	$10, %rbx
	movl	$12, (%r10)
	movl	$3, %r8d
	movl	$-16, %r10d
	leaq	65536(%rax,%rbx), %rdx
	movl	$4, %eax
	jmp	.L188
	.p2align 4,,10
	.p2align 3
.L187:
	cmpq	$127, %rax
	jle	.L202
	movl	$-64, %r10d
	movl	$1, %r8d
	movl	$2, %eax
	cmpq	$2047, %rdx
	jg	.L203
.L188:
	movl	%r8d, %edi
	addq	%r9, %rdi
.L190:
	movl	%edx, %esi
	subq	$1, %rdi
	sarq	$6, %rdx
	andl	$63, %esi
	orl	$-128, %esi
	movb	%sil, 1(%rdi)
	subl	$1, %r8d
	jne	.L190
	orl	%edx, %r10d
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	movb	%r10b, (%r9)
	ret
	.p2align 4,,10
	.p2align 3
.L195:
	.cfi_restore_state
	movl	$-32, %r10d
	movl	$65533, %edx
	movl	$2, %r8d
	movl	$3, %eax
	jmp	.L188
	.p2align 4,,10
	.p2align 3
.L202:
	movb	%al, (%r9)
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	movl	$1, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L184:
	.cfi_restore_state
	movb	%bl, (%r9)
	movzbl	1(%r8), %eax
	popq	%rbx
	.cfi_def_cfa_offset 8
	movb	%al, 1(%r9)
	movl	$2, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L199:
	.cfi_restore 3
	movl	$1, %eax
	ret
.L203:
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	xorl	%r8d, %r8d
	cmpq	$65535, %rdx
	movl	$3840, %r10d
	setg	%r8b
	leal	3(%r8), %eax
	addl	$2, %r8d
	movl	%eax, %ecx
	sarl	%cl, %r10d
	jmp	.L188
	.cfi_endproc
.LFE6494:
	.size	tfsjson_decode_escape, .-tfsjson_decode_escape
	.section	.text.tfsjson_decode_blocks,"ax",@progbits
	.p2align 4
	.type	tfsjson_decode_blocks, @function
tfsjson_decode_blocks:
.LFB6500:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	vpxor	%xmm0, %xmm0, %xmm0
	movl	%ecx, %r9d
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%r15
	.cfi_offset 15, -24
	movl	%edx, %r15d
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	.cfi_offset 14, -32
	.cfi_offset 13, -40
	.cfi_offset 12, -48
	.cfi_offset 3, -56
	movq	%rdi, %rbx
	andq	$-32, %rsp
	subq	$320, %rsp
	movq	%fs:40, %rax
	movq	%rax, 312(%rsp)
	movl	$64, %eax
	cmpl	%eax, %r15d
	cmovbe	%r15, %rax
	leaq	48(%rsp,%rax), %r13
	vmovdqu	%ymm0, 0(%r13)
	vmovdqu	%ymm0, 32(%r13)
	cmpl	$63, %r15d
	jbe	.L205
	movl	$92, %eax
	addq	%rsi, %r15
	movq	%rdi, %r12
	vmovd	%eax, %xmm2
	vmovdqu	-64(%r15), %ymm3
	vmovdqu	-32(%r15), %ymm4
	leaq	tfsjson_escapes(%rip), %r8
	vpbroadcastb	%xmm2, %ymm2
	vpcmpeqb	-32(%r15), %ymm2, %ymm1
	vpcmpeqb	-64(%r15), %ymm2, %ymm0
	vmovdqu	%ymm3, 48(%rsp)
	vmovdqu	%ymm4, 80(%rsp)
	vpmovmskb	%ymm1, %r14d
	vpmovmskb	%ymm0, %eax
	salq	$32, %r14
	orq	%rax, %r14
	xorl	%eax, %eax
	shrq	%r14
	jmp	.L211
	.p2align 4,,10
	.p2align 3
.L206:
	xorl	%edx, %edx
	movq	%r15, %rdi
	tzcntq	%rax, %rdx
	leaq	(%rsi,%rdx), %r11
	addq	%rdx, %r12
	shrx	%rdx, %rax, %r10
	subq	%r11, %rdi
	cmpq	$1, %rdi
	jle	.L220
	movzbl	1(%r11), %eax
	movzbl	(%r8,%rax), %eax
	movb	%al, (%r12)
	testb	%al, %al
	je	.L209
	addq	$1, %r12
	movl	$2, %edx
	movl	$2, %eax
.L210:
	leaq	(%r11,%rdx), %rsi
	movq	%r15, %rdi
	shrx	%rax, %r10, %rax
	subq	%rsi, %rdi
	cmpq	$63, %rdi
	jle	.L220
.L211:
	vmovdqu	(%rsi), %ymm0
	vmovdqu	32(%rsi), %ymm1
	vmovdqu	%ymm0, (%r12)
	vmovdqu	%ymm1, 32(%r12)
	testq	%rax, %rax
	jne	.L206
	vpcmpeqb	%ymm2, %ymm1, %ymm1
	vpcmpeqb	%ymm2, %ymm0, %ymm0
	vpmovmskb	%ymm1, %eax
	vpmovmskb	%ymm0, %edx
	salq	$32, %rax
	orq	%rdx, %rax
	jne	.L206
	addq	$64, %rsi
	movq	%r15, %rdi
	addq	$64, %r12
	subq	%rsi, %rdi
	cmpq	$63, %rdi
	jg	.L211
	.p2align 4,,10
	.p2align 3
.L220:
	movl	$63, %r15d
	jmp	.L208
	.p2align 4,,10
	.p2align 3
.L205:
	leal	-16(%r15), %edx
	movl	$32, %ecx
	vmovdqu	(%rsi), %xmm2
	movq	%rbx, %r12
	cmpl	%ecx, %edx
	movl	$16, %edi
	vmovdqu	(%rsi,%rdx), %xmm1
	movq	%rdx, %rax
	cmovbe	%edx, %ecx
	cmpl	%edi, %edx
	vmovdqa	%xmm2, 48(%rsp)
	cmovbe	%edx, %edi
	movl	%ecx, %r8d
	movl	%edi, %r10d
	vmovdqu	(%rsi,%r8), %xmm3
	vmovdqu	(%rsi,%r10), %xmm4
	vmovdqu	%xmm4, 48(%rsp,%r10)
	vmovdqu	%xmm3, 48(%rsp,%r8)
	vmovdqu	%xmm1, 48(%rsp,%rdx)
	movl	$92, %edx
	vmovd	%edx, %xmm0
	vpbroadcastb	%xmm0, %xmm0
	vpcmpeqb	%xmm0, %xmm4, %xmm4
	vpcmpeqb	%xmm0, %xmm3, %xmm3
	vpcmpeqb	%xmm0, %xmm2, %xmm2
	vpcmpeqb	%xmm0, %xmm1, %xmm1
	vpmovmskb	%xmm4, %r14d
	vpmovmskb	%xmm3, %edx
	shlx	%rdi, %r14, %r14
	shlx	%rcx, %rdx, %rdx
	orq	%rdx, %r14
	vpmovmskb	%xmm2, %edx
	orq	%rdx, %r14
	vpmovmskb	%xmm1, %edx
	movl	%r15d, %edi
	shlx	%rax, %rdx, %rax
	orq	%rax, %r14
.L208:
	subl	%edi, %r15d
	movq	%r13, %rcx
	leaq	176(%rsp), %rax
	shrx	%r15, %r14, %r14
	btsq	%rdi, %r14
	movl	%edi, %edi
	subq	%rdi, %rcx
	testl	%r9d, %r9d
	je	.L212
	movq	%r12, %rax
	xorl	%r12d, %r12d
.L212:
	vmovdqu	(%rcx), %ymm7
	xorl	%edx, %edx
	movq	%r13, %rsi
	leaq	tfsjson_escapes(%rip), %r15
	tzcntq	%r14, %rdx
	leaq	(%rcx,%rdx), %rdi
	vmovdqu	%ymm7, (%rax)
	vmovdqu	32(%rcx), %ymm7
	shrx	%rdx, %r14, %r14
	subq	%rdi, %rsi
	addq	%rax, %rdx
	vmovdqu	%ymm7, 32(%rax)
	cmpq	$1, %rsi
	jle	.L218
	.p2align 4,,10
	.p2align 3
.L213:
	movzbl	1(%rdi), %eax
	movzbl	(%r15,%rax), %eax
	movb	%al, (%rdx)
	testb	%al, %al
	je	.L216
	leaq	1(%rdx), %rsi
	movl	$2, %ecx
	movl	$2, %edx
.L217:
	addq	%rdi, %rdx
	xorl	%eax, %eax
	shrx	%rcx, %r14, %rcx
	vmovdqu	(%rdx), %ymm5
	vmovdqu	32(%rdx), %ymm6
	tzcntq	%rcx, %rax
	leaq	(%rdx,%rax), %rdi
	leaq	(%rsi,%rax), %rdx
	shrx	%rax, %rcx, %r14
	vmovdqu	%ymm5, (%rsi)
	vmovdqu	%ymm6, 32(%rsi)
	movq	%r13, %rsi
	subq	%rdi, %rsi
	cmpq	$1, %rsi
	jg	.L213
.L218:
	leaq	(%rdx,%rsi), %rax
	testq	%r12, %r12
	je	.L227
	leaq	176(%rsp), %rsi
	movq	%r12, %rdi
	subq	%rsi, %rax
	movq	%rax, %r13
	movl	%eax, %edx
	vzeroupper
	call	tfsjson_copy
	movl	%r13d, %eax
	addq	%r12, %rax
.L215:
	movb	$0, (%rax)
	subl	%ebx, %eax
	movq	312(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L228
	leaq	-40(%rbp), %rsp
	popq	%rbx
	popq	%r12
	popq	%r13
	popq	%r14
	popq	%r15
	popq	%rbp
	.cfi_remember_state
	.cfi_def_cfa 7, 8
	ret
	.p2align 4,,10
	.p2align 3
.L216:
	.cfi_restore_state
	leaq	44(%rsp), %rcx
	movq	%rdx, 16(%rsp)
	movq	%rdi, 24(%rsp)
	call	tfsjson_decode_escape
	movq	16(%rsp), %rdx
	movq	24(%rsp), %rdi
	movl	%eax, %esi
	addq	%rdx, %rsi
	movl	44(%rsp), %edx
	movq	%rdx, %rcx
	jmp	.L217
	.p2align 4,,10
	.p2align 3
.L227:
	vzeroupper
	jmp	.L215
	.p2align 4,,10
	.p2align 3
.L209:
	movq	%r12, %rdx
	movl	%edi, %esi
	leaq	44(%rsp), %rcx
	movq	%r11, %rdi
	movl	%r9d, 12(%rsp)
	movq	%r10, 16(%rsp)
	movq	%r11, 24(%rsp)
	call	tfsjson_decode_escape
	movl	44(%rsp), %edx
	movl	12(%rsp), %r9d
	leaq	tfsjson_escapes(%rip), %r8
	movl	%eax, %eax
	movq	16(%rsp), %r10
	movq	24(%rsp), %r11
	addq	%rax, %r12
	movq	%rdx, %rax
	jmp	.L210
.L228:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6500:
	.size	tfsjson_decode_blocks, .-tfsjson_decode_blocks
	.section	.text.tfsjson_skip_avx2,"ax",@progbits
	.p2align 4
	.type	tfsjson_skip_avx2, @function
tfsjson_skip_avx2:
.LFB6462:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rsi, %r9
	movq	%rdx, %r8
	movq	%r9, %rax
	subq	%rdi, %rax
	movq	%rsp, %rbp
	.cfi_def_cfa_register 6
	pushq	%r14
	pushq	%r13
	pushq	%r12
	pushq	%rbx
	.cfi_offset 14, -24
	.cfi_offset 13, -32
	.cfi_offset 12, -40
	.cfi_offset 3, -48
	movq	(%rdx), %rbx
	movq	8(%rdx), %r12
	movl	16(%rdx), %esi
	movl	20(%rdx), %r10d
	cmpq	$63, %rax
	jle	.L230
	cmpl	$1, %r10d
	ja	.L230
	testl	%esi, %esi
	je	.L230
	movl	$92, %eax
	vmovd	%eax, %xmm3
	movl	$34, %eax
	vmovd	%eax, %xmm2
	vpbroadcastb	%xmm3, %ymm3
	movabsq	$2314885530818453536, %rax
	vmovq	%rax, %xmm6
	movl	$125, %eax
	vpbroadcastb	%xmm2, %ymm2
	vmovd	%eax, %xmm5
	movl	$123, %eax
	vpbroadcastq	%xmm6, %ymm6
	vmovd	%eax, %xmm4
	vpbroadcastb	%xmm5, %ymm5
	vpbroadcastb	%xmm4, %ymm4
.L239:
	vmovdqu	32(%rdi), %ymm1
	vmovdqu	(%rdi), %ymm0
	vpcmpeqb	%ymm3, %ymm1, %ymm8
	vpcmpeqb	%ymm3, %ymm0, %ymm7
	vpmovmskb	%ymm8, %eax
	vpcmpeqb	%ymm2, %ymm1, %ymm8
	vpmovmskb	%ymm7, %edx
	vpcmpeqb	%ymm2, %ymm0, %ymm7
	salq	$32, %rax
	orq	%rdx, %rax
	vpmovmskb	%ymm8, %edx
	movq	%rax, %r11
	salq	$32, %rdx
	vpmovmskb	%ymm7, %ecx
	orq	%rcx, %rdx
	orq	%r12, %r11
	je	.L231
	leaq	(%rax,%rax), %r13
	movq	%rax, %rcx
	orq	%r12, %r13
	testq	%r13, %rax
	je	.L232
	movabsq	$-6148914691236517206, %r13
	andn	%rax, %r12, %r14
	leaq	(%r14,%r14), %rcx
	orq	%r13, %rcx
	subq	%r14, %rcx
	xorq	%r13, %rcx
	xorq	%rcx, %r11
	andq	%rax, %rcx
	movq	%r11, %r13
.L232:
	shrq	$63, %rcx
	andn	%rdx, %r13, %rdx
	movq	%rcx, %r11
.L231:
	testq	%rdx, %rdx
	jne	.L241
	addl	$1, %r10d
	testq	%rbx, %rbx
	jne	.L233
.L241:
	xorl	%r10d, %r10d
.L233:
	leaq	(%rdx,%rdx), %rcx
	xorq	%rdx, %rcx
	leaq	0(,%rcx,4), %rdx
	xorq	%rdx, %rcx
	movq	%rcx, %rdx
	salq	$4, %rdx
	xorq	%rdx, %rcx
	movq	%rcx, %rdx
	salq	$8, %rdx
	xorq	%rdx, %rcx
	movq	%rcx, %rdx
	salq	$16, %rdx
	xorq	%rdx, %rcx
	movq	%rcx, %rdx
	xorq	%rbx, %rcx
	salq	$32, %rdx
	xorq	%rdx, %rcx
	movq	%rcx, %rdx
	andn	%rax, %rcx, %rax
	notq	%rdx
	jne	.L275
	cmpl	$8388543, %esi
	ja	.L275
	vpor	%ymm6, %ymm1, %ymm1
	vpor	%ymm6, %ymm0, %ymm0
	vpcmpeqb	%ymm5, %ymm1, %ymm8
	vpcmpeqb	%ymm5, %ymm0, %ymm7
	vpcmpeqb	%ymm4, %ymm1, %ymm1
	vpcmpeqb	%ymm4, %ymm0, %ymm0
	vpmovmskb	%ymm8, %eax
	vpmovmskb	%ymm7, %ebx
	salq	$32, %rax
	vpmovmskb	%ymm0, %r12d
	orq	%rbx, %rax
	vpmovmskb	%ymm1, %ebx
	salq	$32, %rbx
	movq	%rax, %r13
	orq	%r12, %rbx
	andq	%rdx, %r13
	movq	%rbx, %r12
	popcntq	%r13, %r13
	andq	%rdx, %r12
	cmpl	%esi, %r13d
	jb	.L234
	orq	%rbx, %rax
	andq	%rdx, %rax
	je	.L234
	movl	%esi, %r14d
	jmp	.L238
	.p2align 4,,10
	.p2align 3
.L277:
	addl	$1, %r14d
.L236:
	movq	%rdx, %rbx
	xorq	%rax, %rbx
	cmpq	%rax, %rdx
	je	.L234
	movq	%rbx, %rax
.L238:
	movq	%r12, %rbx
	blsi	%rax, %rdx
	andq	%rdx, %rbx
	jne	.L277
	subl	$1, %r14d
	jne	.L236
	tzcntq	%rdx, %rdx
	xorl	%esi, %esi
	xorl	%r12d, %r12d
	leaq	1(%rdx), %rax
	jmp	.L237
	.p2align 4,,10
	.p2align 3
.L234:
	subl	%r13d, %esi
	sarq	$63, %rcx
	popcntq	%r12, %r12
	movl	$64, %eax
	addl	%r12d, %esi
	movq	%rcx, %rbx
	movq	%r11, %r12
.L237:
	addq	%rax, %rdi
	movq	%r9, %rax
	subq	%rdi, %rax
	cmpq	$63, %rax
	jle	.L275
	cmpl	$1, %r10d
	ja	.L275
	testl	%esi, %esi
	jne	.L239
	.p2align 4,,10
	.p2align 3
.L275:
	vzeroupper
.L230:
	movq	%rbx, (%r8)
	movq	%rdi, %rax
	popq	%rbx
	movq	%r12, 8(%r8)
	popq	%r12
	movl	%esi, 16(%r8)
	popq	%r13
	movl	%r10d, 20(%r8)
	popq	%r14
	popq	%rbp
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE6462:
	.size	tfsjson_skip_avx2, .-tfsjson_skip_avx2
	.section	.text.tfsjson_skip_content,"ax",@progbits
	.p2align 4
	.type	tfsjson_skip_content, @function
tfsjson_skip_content:
.LFB6466:
	.cfi_startproc
	pushq	%r15
	.cfi_def_cfa_offset 16
	.cfi_offset 15, -16
	pushq	%r14
	.cfi_def_cfa_offset 24
	.cfi_offset 14, -24
	pushq	%r13
	.cfi_def_cfa_offset 32
	.cfi_offset 13, -32
	pushq	%r12
	.cfi_def_cfa_offset 40
	.cfi_offset 12, -40
	pushq	%rbp
	.cfi_def_cfa_offset 48
	.cfi_offset 6, -48
	movq	%rdi, %rbp
	pushq	%rbx
	.cfi_def_cfa_offset 56
	.cfi_offset 3, -56
	subq	$136, %rsp
	.cfi_def_cfa_offset 192
	movq	(%rdi), %r13
	movl	8(%rdi), %edx
	movq	%fs:40, %rax
	movq	%rax, 120(%rsp)
	xorl	%eax, %eax
	movl	12(%rdi), %r15d
	leaq	0(%r13,%rdx), %r12
	testl	$134217720, %r15d
	je	.L322
	movq	%rdi, %rbx
.L320:
	testl	$134217712, %r15d
	jne	.L372
.L280:
	testb	$8, %r15b
	jne	.L296
	cmpq	%r12, %r13
	jb	.L297
	jmp	.L298
	.p2align 4,,10
	.p2align 3
.L314:
	addq	$1, %r13
	cmpq	%r13, %r12
	je	.L365
.L297:
	movzbl	0(%r13), %eax
	cmpb	$34, %al
	je	.L298
	orl	$32, %eax
	subl	$123, %eax
	testb	$-3, %al
	jne	.L314
.L298:
	cmpq	%r13, %r12
	je	.L365
	movzbl	0(%r13), %eax
	cmpb	$34, %al
	je	.L373
	orl	$32, %eax
	cmpb	$125, %al
	je	.L374
	movl	%r15d, %eax
	notl	%eax
	testl	$134217712, %eax
	je	.L375
	addl	$16, %r15d
.L317:
	addq	$1, %r13
.L312:
	testl	$134217720, %r15d
	jne	.L320
.L370:
	movl	8(%rbx), %eax
	movq	%r13, %rdx
	subq	(%rbx), %rdx
	movq	%rbx, %rbp
	movq	%r13, %r12
	subl	%edx, %eax
	xorl	%edx, %edx
	jmp	.L279
	.p2align 4,,10
	.p2align 3
.L296:
	cmpq	%r12, %r13
	jnb	.L365
	movq	%r12, %rdx
	movl	$34, %esi
	movq	%r13, %rdi
	subq	%r13, %rdx
	call	memchr@PLT
	testq	%rax, %rax
	je	.L369
	.p2align 4,,10
	.p2align 3
.L302:
	cmpq	%r12, %rax
	jnb	.L301
	cmpq	%rax, %r13
	jnb	.L301
	movq	%rax, %rdx
	jmp	.L304
	.p2align 4,,10
	.p2align 3
.L306:
	subq	$1, %rdx
	cmpq	%rdx, %r13
	je	.L305
.L304:
	cmpb	$92, -1(%rdx)
	je	.L306
.L305:
	movq	%rax, %rcx
	subq	%rdx, %rcx
	andl	$1, %ecx
	je	.L301
	leaq	1(%rax), %rdi
	cmpq	%r12, %rdi
	jnb	.L327
	movq	%r12, %rdx
	movl	$34, %esi
	subq	%rdi, %rdx
	call	memchr@PLT
	testq	%rax, %rax
	jne	.L302
.L327:
	movq	%r12, %rax
.L301:
	cmpq	%rax, %r12
	je	.L369
	leaq	1(%rax), %r13
	andl	$-9, %r15d
	jmp	.L312
.L365:
	movq	%rbx, %rbp
.L371:
	movl	8(%rbp), %eax
	movq	%r12, %rdx
	subq	0(%rbp), %rdx
	subl	%edx, %eax
	movl	$1, %edx
.L279:
	movl	%eax, 8(%rbp)
	movq	%r12, 0(%rbp)
	movl	%r15d, 12(%rbp)
	movq	120(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L376
	addq	$136, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	movl	%edx, %eax
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	ret
.L372:
	.cfi_restore_state
	movl	%r15d, %eax
	movl	%r15d, %r8d
	movq	$0, 24(%rsp)
	shrl	$3, %eax
	shrl	$4, %r8d
	movl	$0, 36(%rsp)
	andl	$1, %eax
	andl	$8388607, %r8d
	negq	%rax
	movl	%r8d, 32(%rsp)
	movq	%rax, 16(%rsp)
	movl	tfsjson_known(%rip), %edx
	cmpl	$2, %edx
	je	.L281
	movq	%r12, %rdx
	xorl	%r10d, %r10d
	movq	%rax, %r9
	xorl	%r14d, %r14d
	subq	%r13, %rdx
	cmpq	$63, %rdx
	jle	.L358
	movl	%r15d, 4(%rsp)
	leaq	48(%rsp), %rdi
	movdqa	.LC17(%rip), %xmm8
	movq	%rbx, 8(%rsp)
.L284:
	cmpl	$1, %r14d
	ja	.L368
	testl	%r8d, %r8d
	je	.L368
	movdqu	0(%r13), %xmm7
	movdqu	16(%r13), %xmm6
	movl	$34, %esi
	movdqu	32(%r13), %xmm5
	movdqu	48(%r13), %xmm4
	movaps	%xmm7, 48(%rsp)
	por	%xmm8, %xmm7
	movaps	%xmm6, 64(%rsp)
	por	%xmm8, %xmm6
	movaps	%xmm5, 80(%rsp)
	por	%xmm8, %xmm5
	movaps	%xmm4, 96(%rsp)
	por	%xmm8, %xmm4
	call	tfsjson_find_in_64
	movl	$92, %esi
	movq	%rax, %rbx
	call	tfsjson_find_in_64
	movl	$123, %esi
	movaps	%xmm7, 48(%rsp)
	movq	%rax, %r11
	movaps	%xmm6, 64(%rsp)
	movaps	%xmm5, 80(%rsp)
	movaps	%xmm4, 96(%rsp)
	call	tfsjson_find_in_64
	movl	$125, %esi
	movq	%rax, %rcx
	call	tfsjson_find_in_64
	movq	%r11, %rsi
	orq	%r10, %rsi
	je	.L285
	leaq	(%r11,%r11), %rbp
	movq	%r11, %rdx
	orq	%r10, %rbp
	testq	%rbp, %r11
	je	.L286
	movabsq	$-6148914691236517206, %r15
	movq	%r10, %rbp
	notq	%rbp
	andq	%r11, %rbp
	leaq	(%rbp,%rbp), %rdx
	orq	%r15, %rdx
	subq	%rbp, %rdx
	xorq	%r15, %rdx
	xorq	%rdx, %rsi
	andq	%r11, %rdx
	movq	%rsi, %rbp
.L286:
	movq	%rdx, %rsi
	notq	%rbp
	shrq	$63, %rsi
	andq	%rbp, %rbx
.L285:
	testq	%r9, %r9
	setne	%dl
	testq	%rbx, %rbx
	jne	.L324
	addl	$1, %r14d
	testb	%dl, %dl
	jne	.L287
.L324:
	xorl	%r14d, %r14d
.L287:
	leaq	(%rbx,%rbx), %rbp
	movl	%r14d, 36(%rsp)
	xorq	%rbp, %rbx
	leaq	0(,%rbx,4), %rbp
	xorq	%rbx, %rbp
	movq	%rbp, %rbx
	salq	$4, %rbx
	xorq	%rbp, %rbx
	movq	%rbx, %rbp
	salq	$8, %rbp
	xorq	%rbx, %rbp
	movq	%rbp, %rbx
	salq	$16, %rbx
	xorq	%rbp, %rbx
	movq	%rbx, %rbp
	xorq	%r9, %rbx
	salq	$32, %rbp
	movq	%rbp, %r9
	xorq	%rbx, %r9
	movq	%r9, %rbx
	notq	%rbx
	testq	%rbx, %r11
	setne	%r11b
	cmpl	$8388543, %r8d
	seta	%bpl
	orb	%bpl, %r11b
	jne	.L359
	movabsq	$6148914691236517205, %r15
	movq	%rax, %r10
	movq	%rcx, %rdx
	andq	%rbx, %r10
	andq	%rbx, %rdx
	movq	%r10, %rbp
	shrq	%rbp
	andq	%r15, %rbp
	movabsq	$3689348814741910323, %r15
	subq	%rbp, %r10
	movabsq	$3689348814741910323, %rbp
	andq	%r10, %rbp
	shrq	$2, %r10
	andq	%r15, %r10
	movabsq	$1085102592571150095, %r15
	addq	%rbp, %r10
	movq	%r10, %rbp
	shrq	$4, %rbp
	addq	%r10, %rbp
	andq	%r15, %rbp
	movabsq	$72340172838076673, %r15
	imulq	%r15, %rbp
	shrq	$56, %rbp
	cmpl	%r8d, %ebp
	jb	.L288
	orq	%rax, %rcx
	andq	%rbx, %rcx
	je	.L288
	movl	4(%rsp), %r15d
	movl	%r8d, %ebx
	jmp	.L292
	.p2align 4,,10
	.p2align 3
.L378:
	addl	$1, %ebx
.L290:
	movq	%rax, %r10
	xorq	%rcx, %r10
	cmpq	%rcx, %rax
	je	.L377
	movq	%r10, %rcx
.L292:
	movq	%rcx, %rax
	movq	%rdx, %r10
	negq	%rax
	andq	%rcx, %rax
	andq	%rax, %r10
	jne	.L378
	subl	$1, %ebx
	jne	.L290
	rep bsfq	%rax, %rax
	movl	%r15d, 4(%rsp)
	xorl	%r9d, %r9d
	xorl	%r8d, %r8d
	addl	$1, %eax
	jmp	.L291
.L377:
	movl	%r15d, 4(%rsp)
.L288:
	movabsq	$6148914691236517205, %rbx
	movq	%rdx, %rax
	movq	%rsi, %r10
	shrq	%rax
	andq	%rbx, %rax
	movabsq	$3689348814741910323, %rbx
	subq	%rax, %rdx
	movabsq	$3689348814741910323, %rax
	andq	%rdx, %rax
	shrq	$2, %rdx
	andq	%rbx, %rdx
	movabsq	$1085102592571150095, %rbx
	addq	%rax, %rdx
	movq	%rdx, %rax
	shrq	$4, %rax
	addq	%rdx, %rax
	andq	%rbx, %rax
	movabsq	$72340172838076673, %rbx
	imulq	%rbx, %rax
	shrq	$56, %rax
	addl	%r8d, %eax
	subl	%ebp, %eax
	sarq	$63, %r9
	movl	%eax, %r8d
	setne	%r11b
	movl	$64, %eax
.L291:
	addq	%rax, %r13
	movq	%r12, %rax
	movl	%r8d, 32(%rsp)
	subq	%r13, %rax
	movq	%r9, 16(%rsp)
	movq	%r10, 24(%rsp)
	cmpq	$63, %rax
	jg	.L284
	movl	4(%rsp), %r15d
	movq	8(%rsp), %rbx
	movl	%r11d, %edx
	jmp	.L283
	.p2align 4,,10
	.p2align 3
.L359:
	movl	4(%rsp), %r15d
	movq	8(%rsp), %rbx
.L283:
	cmpq	$1, %r10
	adcq	$-1, %r13
.L295:
	andl	$-134217721, %r15d
	sall	$4, %r8d
	movzbl	%dl, %eax
	orl	%r8d, %r15d
	sall	$3, %eax
	orl	%eax, %r15d
	testl	$134217720, %r15d
	jne	.L280
	jmp	.L370
	.p2align 4,,10
	.p2align 3
.L373:
	orl	$8, %r15d
	jmp	.L317
.L374:
	subl	$16, %r15d
	jmp	.L317
.L369:
	movq	%rbx, %rbp
	movq	%r12, %rax
	cmpq	%r12, %r13
	jb	.L309
	jmp	.L371
	.p2align 4,,10
	.p2align 3
.L311:
	subq	$1, %rax
	cmpq	%rax, %r13
	je	.L379
.L309:
	cmpb	$92, -1(%rax)
	je	.L311
	movq	%r12, %rdx
	subq	%rax, %rdx
	movq	%rdx, %rax
	andl	$1, %eax
	subq	%rax, %r12
	jmp	.L371
.L379:
	movq	%r12, %rax
	subq	%r13, %rax
	andl	$1, %eax
	subq	%rax, %r12
	jmp	.L371
.L281:
	leaq	16(%rsp), %rdx
	movq	%r13, %rdi
	movq	%r12, %rsi
	call	tfsjson_skip_avx2
	cmpq	$0, 16(%rsp)
	movl	32(%rsp), %r8d
	movq	24(%rsp), %r10
	movq	%rax, %r13
	setne	%dl
	jmp	.L283
.L368:
	testq	%r9, %r9
	movl	4(%rsp), %r15d
	movq	8(%rsp), %rbx
	setne	%dl
	jmp	.L283
.L358:
	testq	%rax, %rax
	setne	%dl
	jmp	.L295
.L375:
	movl	8(%rbx), %eax
	movq	%r13, %rdx
	subq	(%rbx), %rdx
	movq	%rbx, %rbp
	movq	%r13, %r12
	subl	%edx, %eax
	movl	$-1, %edx
	jmp	.L279
.L322:
	movq	%rdx, %rax
	movq	%r13, %r12
	xorl	%edx, %edx
	jmp	.L279
.L376:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6466:
	.size	tfsjson_skip_content, .-tfsjson_skip_content
	.section	.text.tfsjson_strcmp_charp,"ax",@progbits
	.p2align 4
	.globl	tfsjson_strcmp_charp
	.type	tfsjson_strcmp_charp, @function
tfsjson_strcmp_charp:
.LFB6469:
	.cfi_startproc
	endbr64
	movl	%esi, %r8d
	testl	%esi, %esi
	jne	.L384
	jmp	.L390
	.p2align 4,,10
	.p2align 3
.L385:
	movzbl	(%rdi), %eax
	subl	%ecx, %eax
	jne	.L380
	leaq	1(%rdx), %rax
	addq	$1, %rdi
	subl	$1, %r8d
	je	.L391
	movq	%rax, %rdx
.L384:
	movzbl	(%rdx), %ecx
	testb	%cl, %cl
	jne	.L385
	xorl	%eax, %eax
	testl	%r8d, %r8d
	setne	%al
	ret
.L388:
	movl	$-1, %eax
.L380:
	ret
	.p2align 4,,10
	.p2align 3
.L391:
	movzbl	1(%rdx), %eax
.L382:
	testb	%al, %al
	jne	.L388
	xorl	%r8d, %r8d
	xorl	%eax, %eax
	testl	%r8d, %r8d
	setne	%al
	ret
.L390:
	movzbl	(%rdx), %eax
	jmp	.L382
	.cfi_endproc
.LFE6469:
	.size	tfsjson_strcmp_charp, .-tfsjson_strcmp_charp
	.section	.text.tfsjson_strncmp_charp,"ax",@progbits
	.p2align 4
	.globl	tfsjson_strncmp_charp
	.type	tfsjson_strncmp_charp, @function
tfsjson_strncmp_charp:
.LFB6470:
	.cfi_startproc
	endbr64
	movl	%esi, %r8d
	testl	%ecx, %ecx
	je	.L398
	testl	%esi, %esi
	jne	.L395
	jmp	.L394
	.p2align 4,,10
	.p2align 3
.L397:
	movzbl	(%rdi), %eax
	subl	%esi, %eax
	jne	.L392
	subl	$1, %r8d
	addq	$1, %rdx
	subl	$1, %ecx
	je	.L392
	addq	$1, %rdi
	testl	%r8d, %r8d
	je	.L394
.L395:
	movzbl	(%rdx), %esi
	testb	%sil, %sil
	jne	.L397
.L394:
	cmpb	$0, (%rdx)
	jne	.L399
	xorl	%eax, %eax
	testl	%r8d, %r8d
	setne	%al
	ret
.L399:
	movl	$-1, %eax
.L392:
	ret
.L398:
	xorl	%eax, %eax
	ret
	.cfi_endproc
.LFE6470:
	.size	tfsjson_strncmp_charp, .-tfsjson_strncmp_charp
	.section	.text.tfsjson_strstr_charp,"ax",@progbits
	.p2align 4
	.globl	tfsjson_strstr_charp
	.type	tfsjson_strstr_charp, @function
tfsjson_strstr_charp:
.LFB6471:
	.cfi_startproc
	endbr64
	movq	%rdi, %rax
	movl	%esi, %edi
	leaq	(%rax,%rdi), %r11
	movl	%edi, %r10d
	movq	%r11, %r9
	subq	%rdi, %r9
	testq	%rdi, %rdi
	je	.L420
	.p2align 4,,10
	.p2align 3
.L413:
	xorl	%eax, %eax
	jmp	.L407
	.p2align 4,,10
	.p2align 3
.L422:
	cmpb	(%r9,%rax), %cl
	jne	.L410
	addq	$1, %rax
	cmpq	%rax, %rdi
	je	.L421
.L407:
	movzbl	(%rdx,%rax), %ecx
	movl	%eax, %r8d
	testb	%cl, %cl
	jne	.L422
.L408:
	movabsq	$-4294967296, %rax
	andq	%rax, %rsi
	movq	%r9, %rax
	orq	%r10, %rsi
	movq	%rsi, %rdx
	ret
	.p2align 4,,10
	.p2align 3
.L421:
	cmpb	$0, (%rdx,%rdi)
	je	.L408
	addl	$1, %r8d
.L410:
	cmpl	%r10d, %r8d
	je	.L415
	subq	$1, %rdi
	movq	%r11, %r9
	movl	%edi, %r10d
	subq	%rdi, %r9
	testq	%rdi, %rdi
	jne	.L413
.L420:
	cmpb	$0, (%rdx)
	cmovne	%rdi, %r9
	xorl	%r10d, %r10d
	jmp	.L408
.L415:
	xorl	%r9d, %r9d
	xorl	%r10d, %r10d
	jmp	.L408
	.cfi_endproc
.LFE6471:
	.size	tfsjson_strstr_charp, .-tfsjson_strstr_charp
	.section	.text.tfsjson_init,"ax",@progbits
	.p2align 4
	.globl	tfsjson_init
	.type	tfsjson_init, @function
tfsjson_init:
.LFB6472:
	.cfi_startproc
	endbr64
	movl	$-1, %eax
	testl	%ecx, %ecx
	je	.L451
	ret
	.p2align 4,,10
	.p2align 3
.L451:
	movq	%rdi, %r8
	pxor	%xmm0, %xmm0
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movl	%edx, %edi
	movabsq	$4294967296, %rax
	movq	%rsi, (%r8)
	movl	%edx, 8(%r8)
	movl	$4, 12(%r8)
	movq	%rax, 16(%r8)
	movl	$0, 40(%r8)
	movups	%xmm0, 24(%r8)
	movl	tfsjson_known(%rip), %esi
	testl	%esi, %esi
	jne	.L425
	movl	%esi, %eax
	movl	%esi, %ecx
#APP
# 258 "../tfsjson/tfsjson.c" 1
	cpuid
# 0 "" 2
#NO_APP
	cmpl	$6, %eax
	ja	.L426
.L428:
	movl	$1, %eax
.L427:
	movl	%eax, tfsjson_known(%rip)
.L425:
	testl	%edi, %edi
	je	.L435
	movq	(%r8), %r9
	movl	$1, %eax
	leaq	-1+bom.5(%rip), %rcx
	jmp	.L430
	.p2align 4,,10
	.p2align 3
.L432:
	addq	$1, %rax
	cmpl	$2, %edx
	ja	.L431
	cmpl	%edi, %edx
	jnb	.L431
.L430:
	movzbl	(%rcx,%rax), %ebx
	movl	%eax, %edx
	cmpb	%bl, -1(%r9,%rax)
	je	.L432
	leal	-1(%rax), %edx
.L431:
	cmpl	$3, %edx
	je	.L452
	cmpl	%edx, %edi
	je	.L435
	movl	8(%r8), %r10d
.L434:
	movl	%r10d, %esi
	movq	%r9, %rdi
	addq	%r9, %rsi
	call	tfsjson_skip_spaces
	movq	%rax, %rdx
	movq	%rax, (%r8)
	subq	%r9, %rdx
	subl	%edx, %r10d
	movl	%r10d, 8(%r8)
	je	.L435
	movzbl	(%rax), %eax
	leaq	types.4(%rip), %rdx
	movzbl	(%rdx,%rax), %eax
	leal	-1(%rax), %edx
	cmpl	$1, %edx
	jbe	.L453
	cmpl	$1, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	sbbl	%eax, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L435:
	.cfi_restore_state
	movl	$1, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L426:
	.cfi_restore_state
	movl	$1, %eax
	movl	%esi, %ecx
#APP
# 260 "../tfsjson/tfsjson.c" 1
	cpuid
# 0 "" 2
#NO_APP
	notl	%ecx
	andl	$402653184, %ecx
	jne	.L428
	movl	%esi, %ecx
#APP
# 236 "../tfsjson/tfsjson.c" 1
	xgetbv
# 0 "" 2
#NO_APP
	notl	%eax
	testb	$6, %al
	jne	.L428
	movl	$7, %eax
#APP
# 262 "../tfsjson/tfsjson.c" 1
	cpuid
# 0 "" 2
#NO_APP
	notl	%ebx
	andl	$296, %ebx
	jne	.L428
	movl	$2, %eax
	jmp	.L427
	.p2align 4,,10
	.p2align 3
.L453:
	movl	$0, 12(%r8)
	xorl	%eax, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L452:
	.cfi_restore_state
	movl	8(%r8), %eax
	addq	$3, %r9
	movq	%r9, (%r8)
	leal	-3(%rax), %r10d
	movl	%r10d, 8(%r8)
	jmp	.L434
	.cfi_endproc
.LFE6472:
	.size	tfsjson_init, .-tfsjson_init
	.section	.text.tfsjson_feed,"ax",@progbits
	.p2align 4
	.globl	tfsjson_feed
	.type	tfsjson_feed, @function
tfsjson_feed:
.LFB6473:
	.cfi_startproc
	endbr64
	cmpl	8(%rdi), %edx
	jb	.L456
	andl	$-2, 16(%rdi)
	xorl	%eax, %eax
	movq	%rsi, (%rdi)
	movl	%edx, 8(%rdi)
	ret
	.p2align 4,,10
	.p2align 3
.L456:
	movl	$-1, %eax
	ret
	.cfi_endproc
.LFE6473:
	.size	tfsjson_feed, .-tfsjson_feed
	.section	.text.tfsjson_finish,"ax",@progbits
	.p2align 4
	.globl	tfsjson_finish
	.type	tfsjson_finish, @function
tfsjson_finish:
.LFB6474:
	.cfi_startproc
	endbr64
	movl	16(%rdi), %edx
	movq	(%rdi), %rax
	movl	8(%rdi), %ecx
	movl	%edx, %esi
	orl	$1, %esi
	movl	%esi, 16(%rdi)
	movl	$1, %esi
	cmpl	$1, %edx
	ja	.L457
	testl	$134217721, 12(%rdi)
	jne	.L457
	movabsq	$4294977024, %rsi
	addq	%rax, %rcx
	cmpq	%rcx, %rax
	jnb	.L460
	.p2align 4,,10
	.p2align 3
.L459:
	movzbl	(%rax), %edx
	cmpb	$32, %dl
	ja	.L460
	btq	%rdx, %rsi
	jnc	.L460
	addq	$1, %rax
	cmpq	%rax, %rcx
	jne	.L459
.L460:
	xorl	%esi, %esi
	cmpq	%rcx, %rax
	setb	%sil
.L457:
	movl	%esi, %eax
	ret
	.cfi_endproc
.LFE6474:
	.size	tfsjson_finish, .-tfsjson_finish
	.section	.text.tfsjson_value,"ax",@progbits
	.p2align 4
	.globl	tfsjson_value
	.type	tfsjson_value, @function
tfsjson_value:
.LFB6489:
	.cfi_startproc
	endbr64
	cmpl	$1, 12(%rdi)
	jne	.L467
	movl	8(%rdi), %eax
	cmpl	$16, %eax
	jbe	.L467
	movq	(%rdi), %rdx
	movzbl	(%rdx), %ecx
	cmpl	$34, %ecx
	je	.L489
	cmpl	$57, %ecx
	ja	.L474
	movdqa	.LC18(%rip), %xmm2
	movdqu	1(%rdx), %xmm0
	movdqa	.LC19(%rip), %xmm1
	paddb	%xmm2, %xmm0
	pcmpgtb	%xmm1, %xmm0
	pmovmskb	%xmm0, %r9d
	testl	%r9d, %r9d
	je	.L490
	xorl	%r8d, %r8d
	movl	$24, %ecx
	rep bsfl	%r9d, %r8d
	movzbl	1(%rdx,%r8), %r11d
	movq	%r8, %r10
	cmpl	$46, %r11d
	je	.L491
.L477:
	movabsq	$114486648242208, %r9
	btq	%r11, %r9
	jc	.L467
.L480:
	subl	$1, %eax
	movq	%rdx, (%rsi)
	leal	1(%r8), %r9d
	leaq	1(%rdx,%r8), %rdx
	subl	%r8d, %eax
	movl	%r9d, 8(%rsi)
	movl	%ecx, 12(%rsi)
	movl	%eax, 8(%rdi)
	xorl	%eax, %eax
	movq	%rdx, (%rdi)
	movl	$2, 12(%rdi)
	ret
	.p2align 4,,10
	.p2align 3
.L474:
	shrl	$3, %ecx
	xorl	%r8d, %r8d
	leaq	texts.3(%rip), %r10
	andl	$3, %ecx
	sete	%r8b
	leaq	(%rcx,%rcx,4), %r9
	movl	(%rdx,%r8), %r11d
	cmpl	%r11d, (%r10,%r9)
	je	.L492
.L467:
	jmp	tfsjson_value_generic
	.p2align 4,,10
	.p2align 3
.L489:
	movq	24(%rdi), %r8
	leaq	-1(%r8), %rcx
	andq	%r8, %rcx
	je	.L469
	rep bsfq	%rcx, %rcx
	subl	$1, %ecx
.L470:
	cmpb	$34, 1(%rdx,%rcx)
	jne	.L471
	subl	$2, %eax
	leaq	1(%rdx), %r8
	leaq	2(%rdx,%rcx), %rdx
	movl	%ecx, 8(%rsi)
	subl	%ecx, %eax
	movq	%r8, (%rsi)
	movl	$6, 12(%rsi)
	movl	%eax, 8(%rdi)
	xorl	%eax, %eax
	movq	%rdx, (%rdi)
	movl	$2, 12(%rdi)
	ret
	.p2align 4,,10
	.p2align 3
.L491:
	leal	-1(%r9), %ecx
	andl	%r9d, %ecx
	je	.L478
	xorl	%r8d, %r8d
	rep bsfl	%ecx, %r8d
	movq	%r8, %rcx
.L479:
	subl	%r10d, %ecx
	movzbl	1(%rdx,%r8), %r11d
	sall	$4, %ecx
	addl	$24, %ecx
	jmp	.L477
	.p2align 4,,10
	.p2align 3
.L492:
	leaq	types.2(%rip), %r9
	addq	$3, %r8
	movzbl	(%r9,%rcx), %ecx
	jmp	.L480
	.p2align 4,,10
	.p2align 3
.L490:
	cmpl	$33, %eax
	jbe	.L467
	movdqu	17(%rdx), %xmm0
	paddb	%xmm2, %xmm0
	pcmpgtb	%xmm1, %xmm0
	pmovmskb	%xmm0, %ecx
	testl	%ecx, %ecx
	je	.L467
	rep bsfl	%ecx, %ecx
	leal	16(%rcx), %r8d
	movl	$24, %ecx
	movzbl	1(%rdx,%r8), %r11d
	jmp	.L477
	.p2align 4,,10
	.p2align 3
.L471:
	cmpl	$64, %eax
	jbe	.L467
	movl	tfsjson_known(%rip), %eax
	cmpl	$2, %eax
	jne	.L467
	movq	$1, 24(%rdi)
	jmp	tfsjson_value_avx2.constprop.0
	.p2align 4,,10
	.p2align 3
.L469:
	testq	%r8, %r8
	jne	.L471
	movdqu	1(%rdx), %xmm0
	movdqa	%xmm0, %xmm1
	pcmpeqb	.LC4(%rip), %xmm0
	pcmpeqb	.LC5(%rip), %xmm1
	por	%xmm1, %xmm0
	pmovmskb	%xmm0, %ecx
	testl	%ecx, %ecx
	je	.L471
	rep bsfl	%ecx, %ecx
	jmp	.L470
	.p2align 4,,10
	.p2align 3
.L478:
	cmpl	$33, %eax
	jbe	.L467
	movdqu	17(%rdx), %xmm0
	paddb	%xmm2, %xmm0
	pcmpgtb	%xmm1, %xmm0
	pmovmskb	%xmm0, %ecx
	testl	%ecx, %ecx
	je	.L467
	rep bsfl	%ecx, %ecx
	leal	16(%rcx), %r8d
	movq	%r8, %rcx
	jmp	.L479
	.cfi_endproc
.LFE6489:
	.size	tfsjson_value, .-tfsjson_value
	.section	.text.tfsjson_enter,"ax",@progbits
	.p2align 4
	.globl	tfsjson_enter
	.type	tfsjson_enter, @function
tfsjson_enter:
.LFB6490:
	.cfi_startproc
	endbr64
	movl	12(%rdi), %eax
	movl	20(%rdi), %ecx
	andl	$-5, %eax
	cmpl	$1, %eax
	jne	.L497
	movq	(%rdi), %rdx
	movzbl	(%rdx), %r8d
	movl	%r8d, %eax
	orl	$32, %eax
	cmpb	$123, %al
	jne	.L497
	movl	16(%rdi), %esi
	cmpl	$2045, %esi
	ja	.L497
	leal	3(%rcx,%rcx), %eax
	shrl	$5, %r8d
	addl	$2, %esi
	addq	$1, %rdx
	subl	%r8d, %eax
	andl	$-2147483648, %ecx
	subl	$1, 8(%rdi)
	orl	%ecx, %eax
	movl	$0, 12(%rdi)
	movl	%eax, 20(%rdi)
	xorl	%eax, %eax
	movl	%esi, 16(%rdi)
	movq	%rdx, (%rdi)
	ret
	.p2align 4,,10
	.p2align 3
.L497:
	movl	$-1, %eax
	ret
	.cfi_endproc
.LFE6490:
	.size	tfsjson_enter, .-tfsjson_enter
	.section	.text.tfsjson_leave,"ax",@progbits
	.p2align 4
	.globl	tfsjson_leave
	.type	tfsjson_leave, @function
tfsjson_leave:
.LFB6491:
	.cfi_startproc
	endbr64
	cmpl	$1, 16(%rdi)
	jbe	.L516
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movl	12(%rdi), %edx
	movq	%rdi, %rbx
	movl	%edx, %eax
	andl	$-2013265921, %eax
	movl	%eax, 12(%rdi)
	testb	$1, %dl
	jne	.L501
	andl	$134217720, %edx
	jne	.L503
.L502:
	addl	$16, %eax
	andl	$-2, %eax
	movl	%eax, 12(%rbx)
.L503:
	movq	%rbx, %rdi
	call	tfsjson_skip_content
	testl	%eax, %eax
	jne	.L498
	movl	20(%rbx), %edx
	subl	$2, 16(%rbx)
	movl	$2, 12(%rbx)
	movl	%edx, %ecx
	shrl	%ecx
	cmpl	$3, %edx
	jbe	.L505
	movl	%ecx, 20(%rbx)
.L498:
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L501:
	.cfi_restore_state
	notl	%edx
	andl	$134217712, %edx
	jne	.L502
	movl	$-1, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L505:
	.cfi_restore_state
	movl	$1, 20(%rbx)
	movl	$6, 12(%rbx)
	popq	%rbx
	.cfi_def_cfa_offset 8
	ret
.L516:
	.cfi_restore 3
	orl	$-1, %eax
	ret
	.cfi_endproc
.LFE6491:
	.size	tfsjson_leave, .-tfsjson_leave
	.section	.text.unlikely.tfsjson_next_generic,"ax",@progbits
.LCOLDB21:
	.section	.text.tfsjson_next_generic,"ax",@progbits
.LHOTB21:
	.p2align 4
	.type	tfsjson_next_generic, @function
tfsjson_next_generic:
.LFB6475:
	.cfi_startproc
	pushq	%r14
	.cfi_def_cfa_offset 16
	.cfi_offset 14, -16
	pushq	%r13
	.cfi_def_cfa_offset 24
	.cfi_offset 13, -24
	pushq	%r12
	.cfi_def_cfa_offset 32
	.cfi_offset 12, -32
	pushq	%rbp
	.cfi_def_cfa_offset 40
	.cfi_offset 6, -40
	movq	%rsi, %rbp
	pushq	%rbx
	.cfi_def_cfa_offset 48
	.cfi_offset 3, -48
	movq	%rdi, %rbx
	subq	$48, %rsp
	.cfi_def_cfa_offset 96
	movq	%fs:40, %rax
	movq	%rax, 40(%rsp)
	xorl	%eax, %eax
	movq	$0, 8(%rsi)
	movl	12(%rdi), %eax
	movq	$0, (%rsi)
	movl	%eax, %r11d
	andl	$134217721, %r11d
	jne	.L589
	movl	8(%rdi), %esi
	movq	24(%rdi), %r12
	movl	%eax, %edx
	shrl	$27, %edx
	movl	16(%rdi), %r13d
	movq	(%rdi), %r14
	andl	$7, %edx
	cmpl	%r12d, %esi
	movq	%rsi, %r10
	cmovnb	%edx, %r11d
	movl	%eax, %edx
	movq	%r14, %rdi
	shrl	$30, %edx
	andl	$1, %edx
	movl	%edx, 12(%rsp)
	movl	%eax, %edx
	andl	$-2013265923, %eax
	andl	$-2013265921, %edx
	cmpl	$2, %r13d
	cmovb	%eax, %edx
	addq	%r14, %rsi
	movl	%edx, 12(%rbx)
	movl	%edx, %r8d
	call	tfsjson_skip_spaces
	movq	%rax, %r9
	cmpq	%rsi, %rax
	jnb	.L532
	cmpb	$44, (%rax)
	je	.L533
.L536:
	movq	%r9, %rax
	movq	%r9, (%rbx)
	subq	%r14, %rax
	subl	%eax, %r10d
	movl	%r10d, 8(%rbx)
.L534:
	movzbl	(%r9), %eax
	movl	%eax, %edx
	andl	$-33, %edx
	cmpb	$93, %dl
	je	.L564
	movl	12(%rbx), %r8d
	testb	$2, %r8b
	jne	.L538
.L565:
	cmpl	$1, %r13d
	jbe	.L567
	movl	%r8d, %r13d
	andl	$4, %r13d
	je	.L590
	movq	%r9, %rdx
	movl	$3, %ecx
	cmpb	$34, %al
	je	.L544
.L546:
	andl	$-5, %r8d
	movl	%ecx, 20(%rbx)
	movl	%r8d, 12(%rbx)
.L588:
	movzbl	(%rdx), %eax
	jmp	.L542
	.p2align 4,,10
	.p2align 3
.L532:
	subq	%r14, %rax
	movq	%r9, (%rbx)
	subl	%eax, %r10d
	movl	%r10d, 8(%rbx)
	cmpq	%r9, %rsi
	jne	.L534
	cmpl	$1, %r13d
	je	.L538
.L537:
	movl	$1, %eax
	jmp	.L517
	.p2align 4,,10
	.p2align 3
.L590:
	testb	$1, 20(%rbx)
	jne	.L567
	cmpb	$34, %al
	je	.L544
	.p2align 4,,10
	.p2align 3
.L567:
	movq	%r9, %rdx
.L542:
	leaq	types.4(%rip), %rcx
	movzbl	(%rcx,%rax), %eax
	testl	%eax, %eax
	je	.L591
	addl	%eax, %eax
	orl	12(%rsp), %eax
	movl	%eax, 12(%rbp)
	movq	%rdx, %rax
	subq	%r9, %rax
	orl	$1, 12(%rbx)
	subl	%eax, %r10d
	movq	%rdx, (%rbx)
	xorl	%eax, %eax
	movl	%r10d, 8(%rbx)
	movq	$0, 24(%rbx)
.L517:
	movq	40(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L592
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L589:
	.cfi_restore_state
	testb	$1, %al
	je	.L519
	testl	$134217720, %eax
	jne	.L520
	movq	(%rdi), %rdx
	movzbl	(%rdx), %r12d
	movl	%r12d, %ecx
	andl	$-33, %ecx
	cmpb	$91, %cl
	jne	.L593
	movd	8(%rdi), %xmm0
	movd	%eax, %xmm2
	addq	$1, %rdx
	movq	.LC20(%rip), %xmm1
	movq	%rdx, (%rdi)
	punpckldq	%xmm2, %xmm0
	paddd	%xmm1, %xmm0
	movq	%xmm0, 8(%rdi)
.L520:
	movq	%rbx, %rdi
	call	tfsjson_skip_content
	testl	%eax, %eax
	jne	.L517
	movl	12(%rbx), %eax
	andl	$4, %eax
	orl	$2, %eax
	cmpl	$1, 16(%rbx)
	movl	%eax, 12(%rbx)
	ja	.L527
	movl	$6, 12(%rbx)
.L527:
	movq	40(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L594
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	movq	%rbp, %rsi
	movq	%rbx, %rdi
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	jmp	tfsjson_next
	.p2align 4,,10
	.p2align 3
.L519:
	.cfi_restore_state
	call	tfsjson_leave
.L524:
	testl	%eax, %eax
	jne	.L517
	jmp	.L527
	.p2align 4,,10
	.p2align 3
.L544:
	testl	%r11d, %r11d
	jne	.L547
	leaq	1(%r9), %rax
	movq	%rax, 16(%rsp)
.L548:
	leaq	12(%rsp), %rdx
	leaq	16(%rsp), %rdi
	call	tfsjson_string_end
	testl	%eax, %eax
	je	.L586
	movq	16(%rsp), %rdi
	movq	%rdi, %r12
	addq	$1, %rdi
	call	tfsjson_skip_spaces
	subq	%r9, %r12
	movq	%rax, 16(%rsp)
	subl	$1, %r12d
	movq	%rax, %rdx
.L552:
	cmpq	%rsi, %rdx
	jb	.L554
	cmpq	16(%rsp), %rsi
	je	.L595
.L556:
	movl	$0, 12(%rsp)
	movq	%r9, %rdx
.L561:
	testl	%r13d, %r13d
	je	.L588
	movq	0(%rbp), %rax
	negq	%rax
	sbbl	%ecx, %ecx
	addl	$3, %ecx
	jmp	.L546
	.p2align 4,,10
	.p2align 3
.L533:
	testb	$2, %r8b
	jne	.L596
	subq	%r14, %rax
	movq	%r9, (%rbx)
	subl	%eax, %r10d
	movl	%r10d, 8(%rbx)
	movzbl	(%r9), %eax
	movl	%eax, %edx
	andl	$-33, %edx
	cmpb	$93, %dl
	jne	.L565
.L564:
	movq	%r9, 0(%rbp)
	subl	$1, %r10d
	addq	$1, %r9
	movl	$1, 8(%rbp)
	movq	%r9, (%rbx)
	movl	%r10d, 8(%rbx)
	cmpl	$1, %r13d
	jbe	.L538
	movl	20(%rbx), %eax
	subl	$2, %r13d
	movl	$2, 12(%rbx)
	movl	%r13d, 16(%rbx)
	movl	%eax, %edx
	shrl	%edx
	cmpl	$3, %eax
	jbe	.L541
	movl	%edx, 20(%rbx)
.L538:
	orl	$-1, %eax
	jmp	.L517
	.p2align 4,,10
	.p2align 3
.L547:
	movl	%r12d, %edi
	shrq	$32, %r12
	addq	%r9, %rdi
	movq	%rdi, 16(%rsp)
	cmpl	$2, %r11d
	jbe	.L548
	call	tfsjson_skip_spaces
	movq	%rax, 16(%rsp)
	movq	%rax, %rdx
	cmpl	$3, %r11d
	je	.L552
	cmpq	%rsi, %rax
	je	.L597
	cmpl	$4, %r11d
	jne	.L556
.L558:
	leaq	1(%r9), %rax
	movl	%r12d, 8(%rbp)
	movq	%rax, 0(%rbp)
	jmp	.L561
	.p2align 4,,10
	.p2align 3
.L596:
	andl	$-3, %r8d
	leaq	1(%rax), %rdi
	movl	%r8d, 12(%rbx)
	call	tfsjson_skip_spaces
	movq	%rax, %r9
	cmpq	%rax, %rsi
	jne	.L536
	movq	%rsi, %rax
	movq	%rsi, (%rbx)
	subq	%r14, %rax
	subl	%eax, %r10d
	movl	%r10d, 8(%rbx)
	jmp	.L537
	.p2align 4,,10
	.p2align 3
.L593:
	leaq	16(%rsp), %rsi
	call	tfsjson_value
	movl	12(%rbx), %edx
	testl	$2013265920, %edx
	je	.L524
	movq	(%rbx), %rsi
	movl	8(%rbx), %ecx
	cmpb	$34, %r12b
	je	.L598
	leaq	-1(%rsi,%rcx), %rdx
	movl	$1, 8(%rbx)
	movq	%rdx, (%rbx)
	movq	$1, 24(%rbx)
	jmp	.L524
	.p2align 4,,10
	.p2align 3
.L554:
	cmpb	$58, (%rdx)
	je	.L599
	cmpq	16(%rsp), %rsi
	jne	.L556
	jmp	.L571
	.p2align 4,,10
	.p2align 3
.L591:
	movq	$0, 0(%rbp)
	movq	$0, 8(%rbp)
	jmp	.L538
.L598:
	andl	$-2013265929, %edx
	orl	$8, %edx
	movl	%edx, 12(%rbx)
	movq	24(%rbx), %rdx
	subl	%edx, %ecx
	movl	%edx, %edx
	addq	%rdx, %rsi
	movl	%ecx, 8(%rbx)
	movq	%rsi, (%rbx)
	jmp	.L524
.L599:
	leaq	1(%rdx), %rdi
	call	tfsjson_skip_spaces
	movq	%rax, 16(%rsp)
	movq	%rax, %rdx
	cmpq	%rsi, %rax
	jne	.L558
	jmp	.L570
.L592:
	call	__stack_chk_fail@PLT
.L541:
	movl	$1, 20(%rbx)
	movl	$6, 12(%rbx)
	jmp	.L538
.L594:
	call	__stack_chk_fail@PLT
.L595:
	jmp	.L571
.L597:
	jmp	.L555
	.cfi_endproc
	.section	.text.unlikely.tfsjson_next_generic
	.cfi_startproc
	.type	tfsjson_next_generic.cold, @function
tfsjson_next_generic.cold:
.LFSB6475:
.L586:
	.cfi_def_cfa_offset 96
	.cfi_offset 3, -48
	.cfi_offset 6, -40
	.cfi_offset 12, -32
	.cfi_offset 13, -24
	.cfi_offset 14, -16
	movq	40(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L600
	movl	12(%rsp), %r8d
	movq	16(%rsp), %rdx
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	xorl	%ecx, %ecx
	movq	%rbx, %rdi
	movl	$2, %esi
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	jmp	tfsjson_suspend
.L600:
	.cfi_restore_state
	call	__stack_chk_fail@PLT
.L571:
	movl	$3, %r11d
.L555:
	movq	40(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L601
	movl	12(%rsp), %r8d
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	movl	%r12d, %ecx
	movq	%rsi, %rdx
	movq	%rbx, %rdi
	movl	%r11d, %esi
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	jmp	tfsjson_suspend
.L570:
	.cfi_restore_state
	movl	$4, %r11d
	jmp	.L555
.L601:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6475:
	.section	.text.tfsjson_next_generic
	.size	tfsjson_next_generic, .-tfsjson_next_generic
	.section	.text.unlikely.tfsjson_next_generic
	.size	tfsjson_next_generic.cold, .-tfsjson_next_generic.cold
.LCOLDE21:
	.section	.text.tfsjson_next_generic
.LHOTE21:
	.section	.text.tfsjson_next_short,"ax",@progbits
	.p2align 4
	.type	tfsjson_next_short, @function
tfsjson_next_short:
.LFB6481:
	.cfi_startproc
	movzbl	(%rdx), %ecx
	movq	%rdx, %rax
	movl	%ecx, %edx
	cmpb	$32, %cl
	ja	.L603
.L613:
	cmpb	$10, %dl
	jne	.L604
	movabsq	$2314885530818453536, %rdx
	addq	$1, %rax
.L606:
	movq	(%rax), %rcx
	cmpq	%rdx, %rcx
	je	.L646
	xorq	%rdx, %rcx
	xorl	%edx, %edx
	testl	%ecx, %ecx
	jne	.L608
	shrq	$32, %rcx
	addq	$4, %rdx
.L608:
	testw	%cx, %cx
	jne	.L609
	shrq	$16, %rcx
	addq	$2, %rdx
.L609:
	testb	%cl, %cl
	jne	.L610
	addq	$1, %rdx
.L610:
	addq	%rdx, %rax
.L611:
	movzbl	(%rax), %edx
	cmpb	$32, %dl
	jbe	.L647
	movzbl	%dl, %ecx
.L603:
	movl	20(%rdi), %r8d
	testb	$1, %r8b
	je	.L614
	movq	$0, (%rsi)
	movl	$0, 8(%rsi)
.L615:
	movslq	%ecx, %rdx
	leaq	types.4(%rip), %r9
	movzbl	(%r9,%rdx), %edx
	testl	%edx, %edx
	je	.L648
	addl	%edx, %edx
	movl	%edx, 12(%rsi)
	movq	%rax, %rdx
	subq	(%rdi), %rdx
	movq	%rax, (%rdi)
	xorl	%eax, %eax
	subl	%edx, 8(%rdi)
	cmpq	$1, 24(%rdi)
	sete	%al
	movl	$1, 12(%rdi)
	movq	%rax, 24(%rdi)
	xorl	%eax, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L614:
	cmpl	$34, %ecx
	je	.L616
	orl	$32, %ecx
	cmpl	$125, %ecx
	jne	.L631
.L645:
	movq	%rax, (%rsi)
	addq	$1, %rax
	movq	$1, 8(%rsi)
	movq	%rax, %rdx
	subq	(%rdi), %rdx
	movq	%rax, (%rdi)
	movl	%r8d, %eax
	subl	%edx, 8(%rdi)
	shrl	%eax
	subl	$2, 16(%rdi)
	movl	$2, 12(%rdi)
	cmpl	$3, %r8d
	jbe	.L617
	movl	%eax, 20(%rdi)
.L618:
	movl	$-1, %eax
	ret
.L651:
	movzbl	7(%rax), %ecx
	cmpl	$32, %ecx
	ja	.L649
.L631:
	jmp	tfsjson_next_generic
	.p2align 4,,10
	.p2align 3
.L616:
	addq	$1, %rax
	movdqa	.LC5(%rip), %xmm3
	movdqa	.LC4(%rip), %xmm2
	movq	%rax, (%rsi)
	movq	%rax, %rcx
.L619:
	movdqu	(%rcx), %xmm1
	movdqu	(%rcx), %xmm0
	pcmpeqb	%xmm3, %xmm1
	pcmpeqb	%xmm2, %xmm0
	por	%xmm1, %xmm0
	pmovmskb	%xmm0, %r10d
	testl	%r10d, %r10d
	je	.L650
	movl	%r10d, %r9d
	xorl	%edx, %edx
	testb	%r10b, %r10b
	jne	.L622
	shrq	$8, %r9
	addq	$8, %rdx
.L622:
	testb	$15, %r9b
	jne	.L623
	shrq	$4, %r9
	addq	$4, %rdx
.L623:
	testb	$3, %r9b
	jne	.L624
	shrq	$2, %r9
	addq	$2, %rdx
.L624:
	andl	$1, %r9d
	jne	.L625
	addq	$1, %rdx
.L625:
	addq	%rcx, %rdx
	movq	%rdx, %rcx
	subq	%rax, %rcx
	movl	%ecx, 8(%rsi)
	movzwl	(%rdx), %eax
	cmpw	$14882, %ax
	je	.L626
	cmpw	$8226, %ax
	jne	.L631
	cmpb	$58, 2(%rdx)
	jne	.L631
	addq	$1, %rdx
.L626:
	movzbl	2(%rdx), %ecx
	leaq	2(%rdx), %rax
	cmpl	$32, %ecx
	jne	.L615
	movzbl	3(%rdx), %ecx
	leaq	3(%rdx), %rax
	jmp	.L615
	.p2align 4,,10
	.p2align 3
.L650:
	movl	8(%rdi), %edx
	addq	$16, %rcx
	addq	(%rdi), %rdx
	subq	%rcx, %rdx
	cmpq	$19, %rdx
	jg	.L619
	jmp	.L631
	.p2align 4,,10
	.p2align 3
.L604:
	movabsq	$4294976000, %rcx
	btq	%rdx, %rcx
	jnc	.L631
	addq	$1, %rax
	jmp	.L611
	.p2align 4,,10
	.p2align 3
.L648:
	orl	$32, %ecx
	cmpl	$125, %ecx
	jne	.L631
	cmpq	$0, (%rsi)
	jne	.L631
	jmp	.L645
	.p2align 4,,10
	.p2align 3
.L646:
	movl	8(%rdi), %ecx
	leaq	8(%rax), %r8
	addq	(%rdi), %rcx
	subq	%r8, %rcx
	cmpq	$28, %rcx
	jle	.L651
	movq	%r8, %rax
	jmp	.L606
	.p2align 4,,10
	.p2align 3
.L647:
	movl	8(%rdi), %ecx
	addq	(%rdi), %rcx
	subq	%rax, %rcx
	cmpq	$28, %rcx
	jg	.L613
	jmp	.L631
	.p2align 4,,10
	.p2align 3
.L617:
	movl	$1, 20(%rdi)
	movl	$6, 12(%rdi)
	jmp	.L618
.L649:
	addq	$7, %rax
	jmp	.L603
	.cfi_endproc
.LFE6481:
	.size	tfsjson_next_short, .-tfsjson_next_short
	.section	.text.tfsjson_next_string_avx2,"ax",@progbits
	.p2align 4
	.type	tfsjson_next_string_avx2, @function
tfsjson_next_string_avx2:
.LFB6485:
	.cfi_startproc
	movq	32(%rdi), %rax
	cmpq	32(%rdi), %rdx
	jne	.L653
	movq	%rax, %rdx
.L653:
	vmovdqu	(%rdx), %ymm1
	vmovdqa	.LC23(%rip), %ymm0
	xorl	%r8d, %r8d
	vpshufb	%ymm1, %ymm0, %ymm2
	vpshufb	32(%rdx), %ymm0, %ymm0
	vpcmpeqb	32(%rdx), %ymm0, %ymm0
	vpcmpeqb	%ymm2, %ymm1, %ymm2
	vpmovmskb	%ymm0, %eax
	vmovdqa	.LC24(%rip), %ymm0
	vpmovmskb	%ymm2, %ecx
	salq	$32, %rax
	vpshufb	%ymm1, %ymm0, %ymm0
	orq	%rcx, %rax
	vpcmpeqb	%ymm1, %ymm0, %ymm0
	vpmovmskb	%ymm0, %ecx
	notq	%rcx
	tzcntq	%rcx, %r8
	movq	%r8, %rcx
	addq	%rdx, %rcx
	cmpb	$34, (%rcx)
	jne	.L655
	movq	.LC25(%rip), %rdx
	movq	$0, (%rsi)
	shrx	%r8, %rax, %rax
	movq	%rdx, 8(%rsi)
	movq	%rcx, %rdx
	subq	(%rdi), %rdx
	movq	%rax, 24(%rdi)
	xorq	$1, %rax
	tzcntq	%rax, %rax
	subl	%edx, 8(%rdi)
	leaq	2(%rcx,%rax), %rax
	movq	%rcx, (%rdi)
	movq	%rax, 32(%rdi)
	xorl	%eax, %eax
	movl	$1, 12(%rdi)
	vzeroupper
	ret
	.p2align 4,,10
	.p2align 3
.L655:
	movl	$0, 40(%rdi)
	vzeroupper
	jmp	tfsjson_next_short
	.cfi_endproc
.LFE6485:
	.size	tfsjson_next_string_avx2, .-tfsjson_next_string_avx2
	.section	.text.tfsjson_next_avx2,"ax",@progbits
	.p2align 4
	.type	tfsjson_next_avx2, @function
tfsjson_next_avx2:
.LFB6484:
	.cfi_startproc
	movq	32(%rdi), %rax
	movq	%rsi, %r8
	cmpq	32(%rdi), %rdx
	jne	.L657
	movq	%rax, %rdx
.L657:
	vmovdqu	(%rdx), %ymm1
	vmovdqa	.LC23(%rip), %ymm0
	xorl	%r9d, %r9d
	vpshufb	%ymm1, %ymm0, %ymm2
	vpshufb	32(%rdx), %ymm0, %ymm0
	vpcmpeqb	32(%rdx), %ymm0, %ymm0
	vpcmpeqb	%ymm2, %ymm1, %ymm2
	vpmovmskb	%ymm0, %esi
	vmovdqa	.LC24(%rip), %ymm0
	vpmovmskb	%ymm2, %eax
	salq	$32, %rsi
	vpshufb	%ymm1, %ymm0, %ymm0
	orq	%rax, %rsi
	blsr	%rax, %rax
	vpcmpeqb	%ymm1, %ymm0, %ymm0
	vpmovmskb	%ymm0, %ecx
	notq	%rcx
	tzcntq	%rcx, %r9
	cmpb	$34, (%rdx,%r9)
	movq	%r9, %rcx
	jne	.L658
	testq	%rax, %rax
	je	.L677
.L659:
	xorl	%r9d, %r9d
	addq	$1, %rcx
	tzcntq	%rax, %r9
	leaq	(%rdx,%r9), %r10
	movq	%r9, %rax
	addq	%rcx, %rdx
	shrx	%r9, %rsi, %rsi
	movzwl	(%r10), %r11d
	movq	%rsi, %r9
	subq	%rcx, %rax
	movq	%rdx, (%r8)
	movl	%eax, 8(%r8)
	shrq	$2, %r9
	cmpw	$14882, %r11w
	jne	.L678
.L660:
	movzbl	2(%r10), %edx
	leaq	2(%r10), %rax
	cmpb	$32, %dl
	jne	.L663
	shrq	%r9
	movzbl	1(%rax), %edx
	addq	$1, %rax
.L663:
	leaq	types.4(%rip), %rcx
	movzbl	(%rcx,%rdx), %edx
	testl	%edx, %edx
	je	.L661
	addl	%edx, %edx
	movl	%edx, 12(%r8)
	movq	%rax, %rdx
	subq	(%rdi), %rdx
	movq	%r9, 24(%rdi)
	xorq	$1, %r9
	tzcntq	%r9, %r9
	movq	%rax, (%rdi)
	subl	%edx, 8(%rdi)
	leaq	2(%rax,%r9), %rax
	movq	%rax, 32(%rdi)
	xorl	%eax, %eax
	movl	$1, 12(%rdi)
	vzeroupper
	ret
	.p2align 4,,10
	.p2align 3
.L678:
	cmpw	$8226, %r11w
	jne	.L661
	cmpb	$58, 2(%r10)
	je	.L662
.L661:
	movq	%r8, %rsi
	vzeroupper
	jmp	tfsjson_next_generic
	.p2align 4,,10
	.p2align 3
.L677:
	blsr	%rsi, %rax
	jne	.L659
	.p2align 4,,10
	.p2align 3
.L658:
	cmpl	$32, %r9d
	jne	.L665
	movq	%rdx, %rax
	subq	(%rdi), %rax
	cmpq	$31, %rax
	jg	.L665
	cmpl	$104, 8(%rdi)
	jbe	.L665
	movq	%r8, %rsi
	vzeroupper
	jmp	tfsjson_next_indented
	.p2align 4,,10
	.p2align 3
.L665:
	movq	%r8, %rsi
	vzeroupper
	jmp	tfsjson_next_short
	.p2align 4,,10
	.p2align 3
.L662:
	shrq	$3, %rsi
	addq	$1, %r10
	movq	%rsi, %r9
	jmp	.L660
	.cfi_endproc
.LFE6484:
	.size	tfsjson_next_avx2, .-tfsjson_next_avx2
	.section	.text.tfsjson_next_indented,"ax",@progbits
	.p2align 4
	.type	tfsjson_next_indented, @function
tfsjson_next_indented:
.LFB6483:
	.cfi_startproc
	addq	$32, %rdx
	jmp	tfsjson_next_avx2
	.cfi_endproc
.LFE6483:
	.size	tfsjson_next_indented, .-tfsjson_next_indented
	.section	.text.tfsjson_next,"ax",@progbits
	.p2align 4
	.globl	tfsjson_next
	.type	tfsjson_next, @function
tfsjson_next:
.LFB6486:
	.cfi_startproc
	endbr64
	movl	8(%rdi), %ecx
	movq	(%rdi), %rdx
	movl	12(%rdi), %eax
	cmpl	$71, %ecx
	jbe	.L681
	cmpl	$2, %eax
	jne	.L682
	movzbl	(%rdx), %eax
	cmpb	$44, %al
	jne	.L683
	addq	$1, %rdx
.L684:
	testb	$1, 20(%rdi)
	jne	.L685
	movl	tfsjson_known(%rip), %eax
	cmpl	$2, %eax
	jne	.L722
	jmp	tfsjson_next_avx2
	.p2align 4,,10
	.p2align 3
.L685:
	movl	40(%rdi), %eax
	testl	%eax, %eax
	jne	.L723
.L722:
	jmp	tfsjson_next_short
	.p2align 4,,10
	.p2align 3
.L681:
	cmpl	$2, %eax
	je	.L724
	testl	%eax, %eax
	jne	.L688
.L690:
	cmpl	$39, %ecx
	ja	.L722
.L688:
	jmp	tfsjson_next_generic
	.p2align 4,,10
	.p2align 3
.L682:
	testl	%eax, %eax
	je	.L684
	jmp	.L688
	.p2align 4,,10
	.p2align 3
.L683:
	cmpb	$32, %al
	ja	.L706
.L691:
	movq	%rdx, %r8
.L701:
	cmpb	$10, %al
	jne	.L694
	leaq	1(%r8), %r9
	movabsq	$2314885530818453536, %r8
.L696:
	movq	(%r9), %rax
	cmpq	%r8, %rax
	je	.L725
	xorq	%r8, %rax
	xorl	%r8d, %r8d
	testl	%eax, %eax
	jne	.L697
	shrq	$32, %rax
	addq	$4, %r8
.L697:
	testw	%ax, %ax
	jne	.L698
	shrq	$16, %rax
	addq	$2, %r8
.L698:
	testb	%al, %al
	jne	.L699
	addq	$1, %r8
.L699:
	addq	%r9, %r8
.L700:
	movzbl	(%r8), %eax
	cmpb	$32, %al
	ja	.L692
	movl	%ecx, %r9d
	addq	%rdx, %r9
	subq	%r8, %r9
	cmpq	$28, %r9
	jg	.L701
	jmp	.L688
	.p2align 4,,10
	.p2align 3
.L706:
	movq	%rdx, %r8
.L692:
	orl	$32, %eax
	cmpb	$125, %al
	jne	.L688
	movq	%r8, (%rsi)
	addq	$1, %r8
	movq	%r8, %rax
	movq	$1, 8(%rsi)
	subq	%rdx, %rax
	subl	$2, 16(%rdi)
	subl	%eax, %ecx
	movl	20(%rdi), %eax
	movq	%r8, (%rdi)
	movl	%ecx, 8(%rdi)
	movl	%eax, %edx
	movl	$2, 12(%rdi)
	shrl	%edx
	cmpl	$3, %eax
	jbe	.L704
	movl	%edx, 20(%rdi)
.L711:
	movl	$-1, %eax
	ret
	.p2align 4,,10
	.p2align 3
.L723:
	jmp	tfsjson_next_string_avx2
	.p2align 4,,10
	.p2align 3
.L724:
	testl	%ecx, %ecx
	je	.L688
	movzbl	(%rdx), %eax
	cmpb	$44, %al
	jne	.L689
	addq	$1, %rdx
	jmp	.L690
.L689:
	cmpb	$32, %al
	ja	.L706
	cmpl	$28, %ecx
	ja	.L691
	movabsq	$4294977024, %r10
	movl	%ecx, %r8d
	movq	%rdx, %r9
	leaq	-1(%rdx,%r8), %r8
	cmpq	%r8, %rdx
	jb	.L702
	jmp	.L688
	.p2align 4,,10
	.p2align 3
.L726:
	btq	%rax, %r10
	jnc	.L688
	addq	$1, %r9
	movzbl	(%r9), %eax
	cmpq	%r9, %r8
	je	.L692
.L702:
	cmpb	$32, %al
	jbe	.L726
	movq	%r9, %r8
	jmp	.L692
.L694:
	movabsq	$4294976000, %r9
	btq	%rax, %r9
	jnc	.L688
	addq	$1, %r8
	jmp	.L700
.L725:
	movl	%ecx, %eax
	leaq	8(%r9), %r10
	addq	%rdx, %rax
	subq	%r10, %rax
	cmpq	$28, %rax
	jle	.L727
	movq	%r10, %r9
	jmp	.L696
.L704:
	movl	$1, 20(%rdi)
	movl	$6, 12(%rdi)
	jmp	.L711
.L727:
	movzbl	7(%r9), %eax
	leaq	7(%r9), %r8
	jmp	.L692
	.cfi_endproc
.LFE6486:
	.size	tfsjson_next, .-tfsjson_next
	.section	.text.tfsjson_type,"ax",@progbits
	.p2align 4
	.globl	tfsjson_type
	.type	tfsjson_type, @function
tfsjson_type:
.LFB6492:
	.cfi_startproc
	endbr64
	movl	12(%rdi), %eax
	shrl	%eax
	andl	$7, %eax
	ret
	.cfi_endproc
.LFE6492:
	.size	tfsjson_type, .-tfsjson_type
	.section	.text.tfsjson_decode,"ax",@progbits
	.p2align 4
	.globl	tfsjson_decode
	.type	tfsjson_decode, @function
tfsjson_decode:
.LFB6495:
	.cfi_startproc
	endbr64
	pushq	%r15
	.cfi_def_cfa_offset 16
	.cfi_offset 15, -16
	pushq	%r14
	.cfi_def_cfa_offset 24
	.cfi_offset 14, -24
	pushq	%r13
	.cfi_def_cfa_offset 32
	.cfi_offset 13, -32
	pushq	%r12
	.cfi_def_cfa_offset 40
	.cfi_offset 12, -40
	pushq	%rbp
	.cfi_def_cfa_offset 48
	.cfi_offset 6, -48
	pushq	%rbx
	.cfi_def_cfa_offset 56
	.cfi_offset 3, -56
	subq	$40, %rsp
	.cfi_def_cfa_offset 96
	movl	8(%rsi), %ebp
	movq	(%rsi), %rbx
	movq	%fs:40, %rax
	movq	%rax, 24(%rsp)
	xorl	%eax, %eax
	testl	%ebp, %ebp
	je	.L729
	movq	%rdi, %r12
	movq	%rdx, %r13
	movq	%rbx, %r14
	testb	$1, 12(%rsi)
	jne	.L732
	movq	24(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L752
	movl	%ebp, %edx
	movq	%rbx, %rsi
.L751:
	addq	$40, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	movq	%r12, %rdi
	movq	%r13, %rax
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	jmp	*%rax
	.p2align 4,,10
	.p2align 3
.L754:
	.cfi_restore_state
	cmpl	$15, %ebp
	ja	.L753
	addq	$1, %rbx
	subl	$1, %ebp
.L741:
	testl	%ebp, %ebp
	je	.L739
.L732:
	cmpb	$92, (%rbx)
	jne	.L754
	cmpl	$1, %ebp
	je	.L755
	leaq	20(%rsp), %r15
	leaq	16(%rsp), %rcx
	movl	%ebp, %esi
	movq	%rbx, %rdi
	movq	%r15, %rdx
	call	tfsjson_decode_escape
	cmpq	%r14, %rbx
	je	.L740
	movl	%ebx, %edx
	movl	%eax, 12(%rsp)
	movq	%r14, %rsi
	movq	%r12, %rdi
	subl	%r14d, %edx
	call	*%r13
	movl	12(%rsp), %eax
.L740:
	movl	%eax, %edx
	movq	%r15, %rsi
	movq	%r12, %rdi
	call	*%r13
	movl	16(%rsp), %edx
	addq	%rdx, %rbx
	subl	%edx, %ebp
	movq	%rbx, %r14
	jmp	.L741
	.p2align 4,,10
	.p2align 3
.L753:
	movdqu	(%rbx), %xmm0
	pcmpeqb	.LC4(%rip), %xmm0
	pmovmskb	%xmm0, %eax
	testl	%eax, %eax
	jne	.L756
	movl	$16, %edx
	movl	$16, %eax
.L736:
	addq	%rdx, %rbx
	subl	%eax, %ebp
	jmp	.L741
	.p2align 4,,10
	.p2align 3
.L756:
	xorl	%edx, %edx
	rep bsfl	%eax, %edx
	movq	%rdx, %rax
	jmp	.L736
	.p2align 4,,10
	.p2align 3
.L755:
	addq	$1, %rbx
.L739:
	cmpq	%r14, %rbx
	je	.L729
	movq	24(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L752
	movl	%ebx, %edx
	movq	%r14, %rsi
	subl	%r14d, %edx
	jmp	.L751
	.p2align 4,,10
	.p2align 3
.L729:
	movq	24(%rsp), %rax
	subq	%fs:40, %rax
	jne	.L752
	addq	$40, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	ret
.L752:
	.cfi_restore_state
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6495:
	.size	tfsjson_decode, .-tfsjson_decode
	.section	.text.tfsjson_decode_buffer,"ax",@progbits
	.p2align 4
	.globl	tfsjson_decode_buffer
	.type	tfsjson_decode_buffer, @function
tfsjson_decode_buffer:
.LFB6501:
	.cfi_startproc
	endbr64
	pushq	%r14
	.cfi_def_cfa_offset 16
	.cfi_offset 14, -16
	pushq	%r13
	.cfi_def_cfa_offset 24
	.cfi_offset 13, -24
	movq	%rdi, %r13
	pushq	%r12
	.cfi_def_cfa_offset 32
	.cfi_offset 12, -32
	pushq	%rbp
	.cfi_def_cfa_offset 40
	.cfi_offset 6, -40
	pushq	%rbx
	.cfi_def_cfa_offset 48
	.cfi_offset 3, -48
	movl	%esi, %ebx
	movq	%rdx, %rsi
	subq	$48, %rsp
	.cfi_def_cfa_offset 96
	movq	%fs:40, %rax
	movq	%rax, 40(%rsp)
	xorl	%eax, %eax
	movl	8(%rdx), %eax
	testb	$1, 12(%rdx)
	je	.L758
	cmpl	%ebx, %eax
	jnb	.L759
	cmpl	$15, %eax
	jbe	.L760
	movl	tfsjson_known(%rip), %edx
	cmpl	$2, %edx
	je	.L793
.L760:
	movq	(%rsi), %rbp
	movdqa	.LC4(%rip), %xmm1
	movq	%r13, %rbx
	leaq	tfsjson_escapes(%rip), %r14
	leaq	0(%rbp,%rax), %r12
	.p2align 4,,10
	.p2align 3
.L763:
	movq	%r12, %rax
	subq	%rbp, %rax
	cmpq	$15, %rax
	jle	.L768
	movdqu	0(%rbp), %xmm0
	movups	%xmm0, (%rbx)
	pcmpeqb	%xmm1, %xmm0
	pmovmskb	%xmm0, %eax
	testl	%eax, %eax
	je	.L764
	rep bsfl	%eax, %eax
	addq	%rax, %rbp
	addq	%rax, %rbx
.L768:
	cmpq	%r12, %rbp
	jnb	.L785
	movq	%r12, %rdx
	subq	%rbp, %rdx
	addq	%rbx, %rdx
	jmp	.L766
	.p2align 4,,10
	.p2align 3
.L769:
	addq	$1, %rbx
	addq	$1, %rbp
	movb	%al, -1(%rbx)
	cmpq	%rbx, %rdx
	je	.L765
.L766:
	movzbl	0(%rbp), %eax
	cmpb	$92, %al
	jne	.L769
	movq	%r12, %rsi
	subq	%rbp, %rsi
	cmpq	$1, %rsi
	je	.L785
	movzbl	1(%rbp), %eax
	movzbl	(%r14,%rax), %eax
	movb	%al, (%rbx)
	testb	%al, %al
	je	.L770
	addq	$1, %rbx
	movl	$2, %eax
.L771:
	addq	%rax, %rbp
	jmp	.L763
	.p2align 4,,10
	.p2align 3
.L759:
	movq	%rdi, 16(%rsp)
	movl	%ebx, 24(%rsp)
	movl	$0, 28(%rsp)
	testl	%eax, %eax
	jne	.L794
	testl	%ebx, %ebx
	je	.L757
.L781:
	movb	$0, 0(%r13)
.L757:
	movq	40(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L792
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L764:
	.cfi_restore_state
	addq	$16, %rbp
	addq	$16, %rbx
	jmp	.L763
	.p2align 4,,10
	.p2align 3
.L758:
	movq	%rdi, 16(%rsp)
	movl	%ebx, 24(%rsp)
	movl	$0, 28(%rsp)
	testl	%ebx, %ebx
	je	.L757
	cmpl	%eax, %ebx
	movl	%eax, %edx
	movq	(%rsi), %rsi
	movl	%eax, 12(%rsp)
	cmovbe	%ebx, %edx
	call	tfsjson_copy
	movl	12(%rsp), %eax
	jmp	.L778
.L785:
	movq	%rbx, %rdx
	.p2align 4,,10
	.p2align 3
.L765:
	movq	%rdx, %rax
	cmpq	%rbp, %r12
	je	.L773
	movb	$92, (%rdx)
	addq	$1, %rax
.L773:
	movb	$0, (%rax)
	subl	%r13d, %eax
	jmp	.L757
.L794:
	leaq	16(%rsp), %rdi
	leaq	tfsjson_buffer_append(%rip), %rdx
	call	tfsjson_decode
	movl	28(%rsp), %eax
	testl	%ebx, %ebx
	je	.L757
.L778:
	cmpl	%ebx, %eax
	jb	.L795
	leal	-1(%rbx), %edx
	addq	%rdx, %r13
	jmp	.L781
.L770:
	movq	%rbx, %rdx
	leaq	16(%rsp), %rcx
	movq	%rbp, %rdi
	call	tfsjson_decode_escape
	movl	%eax, %eax
	addq	%rax, %rbx
	movl	16(%rsp), %eax
	jmp	.L771
.L793:
	movq	40(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L792
	subl	%eax, %ebx
	xorl	%ecx, %ecx
	movq	(%rsi), %rsi
	movl	%eax, %edx
	cmpl	$63, %ebx
	seta	%cl
	addq	$48, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 48
	popq	%rbx
	.cfi_def_cfa_offset 40
	popq	%rbp
	.cfi_def_cfa_offset 32
	popq	%r12
	.cfi_def_cfa_offset 24
	popq	%r13
	.cfi_def_cfa_offset 16
	popq	%r14
	.cfi_def_cfa_offset 8
	jmp	tfsjson_decode_blocks
.L792:
	.cfi_restore_state
	call	__stack_chk_fail@PLT
.L795:
	movl	%eax, %edx
	addq	%rdx, %r13
	jmp	.L781
	.cfi_endproc
.LFE6501:
	.size	tfsjson_decode_buffer, .-tfsjson_decode_buffer
	.section	.text.tfsjson_number_text.constprop.0,"ax",@progbits
	.p2align 4
	.type	tfsjson_number_text.constprop.0, @function
tfsjson_number_text.constprop.0:
.LFB6522:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	pushq	%rbx
	.cfi_def_cfa_offset 24
	.cfi_offset 3, -24
	movq	%rdx, %rbx
	subq	$8, %rsp
	.cfi_def_cfa_offset 32
	movq	(%rdi), %rdx
	movl	8(%rdi), %eax
	testq	%rdx, %rdx
	je	.L802
	testb	$1, 12(%rdi)
	jne	.L799
.L803:
	movabsq	$4294977024, %rsi
	testl	%eax, %eax
	je	.L808
	.p2align 4,,10
	.p2align 3
.L800:
	movzbl	(%rdx), %ecx
	cmpb	$32, %cl
	ja	.L807
	btq	%rcx, %rsi
	jnc	.L807
	addq	$1, %rdx
	subl	$1, %eax
	jne	.L800
.L808:
	movq	%rdx, %rax
.L805:
	movq	%rax, (%rbx)
	addq	$8, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 24
	movq	%rdx, %rax
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%rbp
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L815:
	.cfi_restore_state
	movabsq	$4294977024, %rdi
	btq	%rcx, %rdi
	jnc	.L806
	movl	%esi, %eax
.L807:
	testl	%eax, %eax
	je	.L808
	leal	-1(%rax), %ecx
	movq	%rcx, %rsi
	movzbl	(%rdx,%rcx), %ecx
	cmpb	$32, %cl
	jbe	.L815
.L806:
	movl	%eax, %eax
	addq	%rdx, %rax
	jmp	.L805
	.p2align 4,,10
	.p2align 3
.L799:
	movq	%rsi, %rbp
	movq	%rdi, %rdx
	movl	$64, %esi
	movq	%rbp, %rdi
	call	tfsjson_decode_buffer
	cmpl	$63, %eax
	ja	.L802
	movq	%rbp, %rdx
	jmp	.L803
	.p2align 4,,10
	.p2align 3
.L802:
	addq	$8, %rsp
	.cfi_def_cfa_offset 24
	xorl	%edx, %edx
	movq	%rdx, %rax
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%rbp
	.cfi_def_cfa_offset 8
	ret
	.cfi_endproc
.LFE6522:
	.size	tfsjson_number_text.constprop.0, .-tfsjson_number_text.constprop.0
	.section	.text.tfsjson_to_bool_generic,"ax",@progbits
	.p2align 4
	.type	tfsjson_to_bool_generic, @function
tfsjson_to_bool_generic:
.LFB6516:
	.cfi_startproc
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movq	%rsi, %rbx
	subq	$96, %rsp
	.cfi_def_cfa_offset 112
	movq	%fs:40, %rax
	movq	%rax, 88(%rsp)
	xorl	%eax, %eax
	leaq	8(%rsp), %rdx
	leaq	16(%rsp), %rsi
	call	tfsjson_number_text.constprop.0
	testq	%rax, %rax
	je	.L829
	movq	8(%rsp), %rdx
	movq	%rdx, %r8
	subq	%rax, %r8
	cmpl	%eax, %edx
	je	.L829
	movl	%r8d, %edi
	xorl	%edx, %edx
	leaq	.LC6(%rip), %rsi
	jmp	.L819
	.p2align 4,,10
	.p2align 3
.L835:
	cmpb	(%rax,%rdx), %cl
	jne	.L827
	addq	$1, %rdx
	cmpq	%rdx, %rdi
	je	.L834
.L819:
	movzbl	(%rsi,%rdx), %ecx
	testb	%cl, %cl
	jne	.L835
.L827:
	xorl	%edx, %edx
	leal	-1(%r8), %edi
	leaq	.LC8(%rip), %rsi
	jmp	.L820
	.p2align 4,,10
	.p2align 3
.L837:
	cmpb	(%rax,%rdx), %cl
	jne	.L829
	leaq	1(%rdx), %rcx
	cmpq	%rdx, %rdi
	je	.L836
	movq	%rcx, %rdx
.L820:
	movzbl	(%rsi,%rdx), %ecx
	testb	%cl, %cl
	jne	.L837
.L829:
	movl	$-1, %eax
.L816:
	movq	88(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L838
	addq	$96, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L834:
	.cfi_restore_state
	cmpb	$0, (%rsi,%rdi)
	jne	.L827
	movl	$1, %eax
.L821:
	movl	%eax, (%rbx)
	xorl	%eax, %eax
	jmp	.L816
	.p2align 4,,10
	.p2align 3
.L836:
	cmpb	$0, 1(%rsi,%rdi)
	jne	.L829
	xorl	%eax, %eax
	jmp	.L821
.L838:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6516:
	.size	tfsjson_to_bool_generic, .-tfsjson_to_bool_generic
	.section	.text.tfsjson_to_double_generic,"ax",@progbits
	.p2align 4
	.type	tfsjson_to_double_generic, @function
tfsjson_to_double_generic:
.LFB6511:
	.cfi_startproc
	pushq	%r15
	.cfi_def_cfa_offset 16
	.cfi_offset 15, -16
	pushq	%r14
	.cfi_def_cfa_offset 24
	.cfi_offset 14, -24
	pushq	%r13
	.cfi_def_cfa_offset 32
	.cfi_offset 13, -32
	pushq	%r12
	.cfi_def_cfa_offset 40
	.cfi_offset 12, -40
	pushq	%rbp
	.cfi_def_cfa_offset 48
	.cfi_offset 6, -48
	movq	%rsi, %rbp
	pushq	%rbx
	.cfi_def_cfa_offset 56
	.cfi_offset 3, -56
	subq	$888, %rsp
	.cfi_def_cfa_offset 944
	movq	%fs:40, %rax
	movq	%rax, 872(%rsp)
	xorl	%eax, %eax
	movq	%rsp, %rdx
	leaq	16(%rsp), %rsi
	call	tfsjson_number_text.constprop.0
	testq	%rax, %rax
	je	.L859
	movq	(%rsp), %rcx
	movq	%rax, %r9
	cmpq	%rax, %rcx
	je	.L859
	movq	%rcx, %rax
	subq	%r9, %rax
	cmpq	$100000000, %rax
	jg	.L859
	movzbl	(%r9), %r14d
	leal	-43(%r14), %eax
	andl	$-3, %eax
	cmpb	$1, %al
	adcq	$0, %r9
	cmpq	%rcx, %r9
	jnb	.L859
	movq	%r9, %rbx
	xorl	%r13d, %r13d
	xorl	%esi, %esi
	xorl	%r12d, %r12d
	xorl	%edi, %edi
	jmp	.L848
	.p2align 4,,10
	.p2align 3
.L938:
	testl	%eax, %eax
	jne	.L898
	testq	%r12, %r12
	jne	.L898
	xorl	%r12d, %r12d
.L843:
	addq	$1, %rbx
	cmpq	%rbx, %rcx
	je	.L847
.L848:
	movzbl	(%rbx), %eax
	movl	%eax, %edx
	subl	$48, %eax
	cmpl	$9, %eax
	jbe	.L938
	testq	%rsi, %rsi
	jne	.L847
	cmpb	$46, %dl
	jne	.L847
	movq	%rbx, %rsi
	addq	$1, %rbx
	cmpq	%rbx, %rcx
	jne	.L848
.L847:
	movq	%rbx, %r8
	subq	%r9, %r8
	testq	%rsi, %rsi
	je	.L939
	cmpq	$1, %r8
	je	.L859
	cmpq	%rcx, %rbx
	jb	.L850
	xorl	%r15d, %r15d
.L854:
	subq	%rbx, %rsi
	leaq	1(%rsi,%r15), %r15
.L862:
	testq	%r12, %r12
	je	.L895
	cmpl	$19, %r13d
	ja	.L871
	cmpq	$-22, %r15
	jl	.L863
	testq	%r15, %r15
	jle	.L940
	movq	%rdi, %rax
	shrq	$53, %rax
	jne	.L865
	leaq	-1(%r15), %rax
	cmpq	$21, %rax
	ja	.L941
.L866:
	pxor	%xmm0, %xmm0
	leaq	tfsjson_powers(%rip), %rax
	cvtsi2sdq	%rdi, %xmm0
	mulsd	(%rax,%r15,8), %xmm0
	jmp	.L851
	.p2align 4,,10
	.p2align 3
.L898:
	testq	%r12, %r12
	cmove	%rbx, %r12
	cmpl	$18, %r13d
	ja	.L846
	leaq	(%rdi,%rdi,4), %rdx
	leaq	(%rax,%rdx,2), %rdi
.L846:
	addl	$1, %r13d
	jmp	.L843
	.p2align 4,,10
	.p2align 3
.L939:
	testq	%r8, %r8
	je	.L859
	cmpq	%rcx, %rbx
	jnb	.L942
.L850:
	movzbl	(%rbx), %eax
	addq	$1000, %r8
	andl	$-33, %eax
	cmpb	$69, %al
	jne	.L859
	leaq	1(%rbx), %rdx
	cmpq	%rcx, %rdx
	jb	.L855
	cmpq	%rdx, %rcx
	je	.L859
	xorl	%r9d, %r9d
	testq	%r8, %r8
	movq	%r9, %r15
	cmovle	%r8, %r15
.L856:
	testq	%rsi, %rsi
	jne	.L854
	jmp	.L862
.L863:
	cmpl	$19, %r13d
	ja	.L871
	movq	%rdi, %rax
	shrq	$53, %rax
	je	.L943
	.p2align 4,,10
	.p2align 3
.L871:
	addq	%r15, %r13
	cmpq	$400, %r13
	jg	.L859
	cmpq	$-400, %r13
	jge	.L867
.L895:
	pxor	%xmm0, %xmm0
.L851:
	cmpb	$45, %r14b
	jne	.L886
	xorpd	.LC28(%rip), %xmm0
.L886:
	movsd	%xmm0, 0(%rbp)
	xorl	%eax, %eax
.L839:
	movq	872(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L944
	addq	$888, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 56
	popq	%rbx
	.cfi_def_cfa_offset 48
	popq	%rbp
	.cfi_def_cfa_offset 40
	popq	%r12
	.cfi_def_cfa_offset 32
	popq	%r13
	.cfi_def_cfa_offset 24
	popq	%r14
	.cfi_def_cfa_offset 16
	popq	%r15
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L855:
	.cfi_restore_state
	movzbl	1(%rbx), %r10d
	leal	-43(%r10), %eax
	testb	$-3, %al
	je	.L945
.L857:
	xorl	%r9d, %r9d
	.p2align 4,,10
	.p2align 3
.L861:
	movsbl	(%rdx), %eax
	leal	-48(%rax), %r11d
	cmpb	$9, %r11b
	ja	.L859
	cmpq	%r9, %r8
	jle	.L860
	subl	$48, %eax
	leaq	(%r9,%r9,4), %r9
	cltq
	leaq	(%rax,%r9,2), %r9
.L860:
	addq	$1, %rdx
	cmpq	%rdx, %rcx
	jne	.L861
.L858:
	cmpq	%r9, %r8
	movq	%r9, %r15
	cmovle	%r8, %r15
	movq	%r15, %rax
	negq	%rax
	cmpb	$45, %r10b
	cmove	%rax, %r15
	jmp	.L856
	.p2align 4,,10
	.p2align 3
.L942:
	testq	%r12, %r12
	je	.L895
	cmpl	$19, %r13d
	ja	.L946
	xorl	%esi, %esi
	xorl	%r15d, %r15d
.L852:
	leaq	8(%rsp), %rdx
	call	tfsjson_divide
	testl	%eax, %eax
	je	.L870
	movsd	8(%rsp), %xmm0
	jmp	.L851
.L945:
	leaq	2(%rbx), %rdx
	cmpq	%rdx, %rcx
	jne	.L947
.L859:
	movl	$-1, %eax
	jmp	.L839
	.p2align 4,,10
	.p2align 3
.L865:
	addq	%r15, %r13
	cmpq	$400, %r13
	jg	.L859
.L937:
	cmpq	%rbx, %r12
	jnb	.L948
.L868:
	xorl	%eax, %eax
	jmp	.L881
	.p2align 4,,10
	.p2align 3
.L949:
	movl	%eax, %ecx
	addl	$1, %eax
	movb	%dl, 80(%rsp,%rcx)
.L874:
	addq	$1, %r12
	cmpq	%rbx, %r12
	jnb	.L880
.L881:
	movzbl	(%r12), %edx
	cmpb	$46, %dl
	je	.L874
	cmpl	$767, %eax
	jbe	.L949
.L875:
	cmpb	$48, %dl
	jne	.L950
	addq	$1, %r12
	cmpq	%rbx, %r12
	jnb	.L880
	movzbl	(%r12), %edx
	cmpb	$46, %dl
	jne	.L875
	jmp	.L874
.L941:
	addq	%r15, %r13
	cmpq	$400, %r13
	jg	.L859
.L867:
	cmpq	%rbx, %r12
	jb	.L868
	leaq	80(%rsp), %r8
	movq	%r8, %rsi
	jmp	.L873
	.p2align 4,,10
	.p2align 3
.L880:
	movl	%eax, %esi
	leaq	80(%rsp), %r8
	subq	%rsi, %r13
	addq	%r8, %rsi
.L873:
	movq	%r13, %r9
	movb	$101, (%rsi)
	negq	%r9
	cmovs	%r13, %r9
	sarq	$63, %r13
	andl	$2, %r13d
	addl	$43, %r13d
.L878:
	movb	%r13b, 1(%rsi)
	leaq	2(%rsi), %r10
	movl	$100000, %edi
	addq	$8, %rsi
	movabsq	$-3689348814741910323, %r11
	.p2align 4,,10
	.p2align 3
.L882:
	movq	%r9, %rax
	xorl	%edx, %edx
	addq	$1, %r10
	divq	%rdi
	movq	%rax, %rcx
	mulq	%r11
	shrq	$3, %rdx
	leaq	(%rdx,%rdx,4), %rax
	addq	%rax, %rax
	subq	%rax, %rcx
	movq	%rdi, %rax
	mulq	%r11
	addl	$48, %ecx
	movb	%cl, -1(%r10)
	movq	%rdx, %rdi
	shrq	$3, %rdi
	cmpq	%rsi, %r10
	jne	.L882
	movb	$0, (%r10)
	xorl	%esi, %esi
	movq	%r8, %rdi
	call	strtod@PLT
	comisd	.LC27(%rip), %xmm0
	jbe	.L851
	jmp	.L859
	.p2align 4,,10
	.p2align 3
.L950:
	leal	-1(%rax), %ecx
	movzbl	80(%rsp,%rcx), %edx
	cmpb	$48, %dl
	je	.L877
	cmpb	$53, %dl
	je	.L877
.L879:
	movl	%eax, %r9d
	leaq	80(%rsp), %r8
	leaq	(%r8,%r9), %rsi
	subq	%r13, %r9
	movl	$45, %r13d
	movb	$101, (%rsi)
	jmp	.L878
.L946:
	cmpq	$400, %r13
	jle	.L937
	jmp	.L859
	.p2align 4,,10
	.p2align 3
.L870:
	addq	%r15, %r13
	jmp	.L867
.L943:
	leaq	-1(%r15), %rax
	cmpq	$21, %rax
	jbe	.L866
	jmp	.L871
.L877:
	addl	$1, %edx
	movb	%dl, 80(%rsp,%rcx)
	jmp	.L879
.L948:
	leaq	80(%rsp), %r8
	movq	%r13, %r9
	movb	$101, 80(%rsp)
	movl	$43, %r13d
	movq	%r8, %rsi
	jmp	.L878
.L947:
	cmpq	%rcx, %rdx
	jb	.L857
	xorl	%r9d, %r9d
	jmp	.L858
.L940:
	movl	%r15d, %esi
	negl	%esi
	jmp	.L852
.L944:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6511:
	.size	tfsjson_to_double_generic, .-tfsjson_to_double_generic
	.section	.text.tfsjson_to_double_short,"ax",@progbits
	.p2align 4
	.type	tfsjson_to_double_short, @function
tfsjson_to_double_short:
.LFB6512:
	.cfi_startproc
	movq	(%rdi), %rax
	movl	8(%rdi), %r8d
	xorl	%r11d, %r11d
	movq	%rsi, %r9
	movl	12(%rdi), %edx
	addq	%rax, %r8
	cmpb	$45, (%rax)
	sete	%r11b
	shrl	$4, %edx
	movq	%r8, %rsi
	leal	-1(%rdx), %r10d
	addq	%r11, %rax
	subq	%r10, %rsi
	cmpq	%rsi, %rax
	jnb	.L952
	xorl	%edx, %edx
	.p2align 4,,10
	.p2align 3
.L953:
	leaq	(%rdx,%rdx,4), %rcx
	movzbl	(%rax), %edx
	addq	$1, %rax
	leaq	-48(%rdx,%rcx,2), %rdx
	cmpq	%rax, %rsi
	jne	.L953
	testq	%r10, %r10
	je	.L962
	cmpb	$46, (%rsi)
	je	.L963
.L952:
	movq	%r9, %rsi
	jmp	tfsjson_to_double_generic
	.p2align 4,,10
	.p2align 3
.L962:
	leaq	signs.1(%rip), %rax
	pxor	%xmm0, %xmm0
	cvtsi2sdq	%rdx, %xmm0
	mulsd	(%rax,%r11,8), %xmm0
	xorl	%eax, %eax
	movsd	%xmm0, (%r9)
	ret
	.p2align 4,,10
	.p2align 3
.L963:
	leaq	1(%rsi), %rax
	cmpq	%r8, %rax
	jnb	.L956
	.p2align 4,,10
	.p2align 3
.L957:
	leaq	(%rdx,%rdx,4), %rcx
	movzbl	(%rax), %edx
	addq	$1, %rax
	leaq	-48(%rdx,%rcx,2), %rdx
	cmpq	%rax, %r8
	jne	.L957
.L956:
	leaq	tfsjson_powers(%rip), %rax
	pxor	%xmm0, %xmm0
	cvtsi2sdq	%rdx, %xmm0
	divsd	-8(%rax,%r10,8), %xmm0
	leaq	signs.1(%rip), %rax
	mulsd	(%rax,%r11,8), %xmm0
	xorl	%eax, %eax
	movsd	%xmm0, (%r9)
	ret
	.cfi_endproc
.LFE6512:
	.size	tfsjson_to_double_short, .-tfsjson_to_double_short
	.section	.text.tfsjson_to_double_long,"ax",@progbits
	.p2align 4
	.type	tfsjson_to_double_long, @function
tfsjson_to_double_long:
.LFB6513:
	.cfi_startproc
	pushq	%r12
	.cfi_def_cfa_offset 16
	.cfi_offset 12, -16
	pushq	%rbp
	.cfi_def_cfa_offset 24
	.cfi_offset 6, -24
	movq	%rsi, %rbp
	pushq	%rbx
	.cfi_def_cfa_offset 32
	.cfi_offset 3, -32
	movq	%rdi, %rbx
	cmpq	$9, %r8
	jbe	.L965
	addq	%r8, %rcx
	cmpq	$20, %rcx
	jbe	.L975
.L965:
	movq	%rbp, %rsi
	movq	%rbx, %rdi
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 24
	popq	%rbp
	.cfi_def_cfa_offset 16
	popq	%r12
	.cfi_def_cfa_offset 8
	jmp	tfsjson_to_double_generic
	.p2align 4,,10
	.p2align 3
.L975:
	.cfi_restore_state
	movq	%rdx, %xmm0
	pxor	%xmm1, %xmm1
	movq	(%rdi), %r12
	movl	8(%rdi), %edi
	punpcklqdq	%xmm0, %xmm1
	movl	$17, %ecx
	movabsq	$3472328296227680304, %rsi
	movdqa	.LC29(%rip), %xmm3
	movdqa	%xmm1, %xmm0
	addq	%r12, %rdi
	subl	%r8d, %ecx
	movdqa	.LC30(%rip), %xmm2
	psllw	$2, %xmm0
	movq	-16(%rdi), %rax
	sall	$3, %ecx
	paddw	%xmm1, %xmm0
	psllw	$9, %xmm0
	xorq	%rsi, %rax
	xorq	-8(%rdi), %rsi
	paddw	%xmm1, %xmm0
	shrq	%cl, %rax
	movq	%rsi, %xmm4
	psrlw	$8, %xmm0
	salq	%cl, %rax
	leal	-1(%r8), %esi
	pmaddwd	%xmm3, %xmm0
	movq	%rax, %xmm1
	packssdw	%xmm0, %xmm0
	punpcklqdq	%xmm4, %xmm1
	pmaddwd	%xmm2, %xmm0
	movq	%xmm0, %rdx
	movdqa	%xmm1, %xmm0
	psllw	$2, %xmm0
	movl	%edx, %edi
	shrq	$32, %rdx
	imulq	$100000000, %rdi, %rdi
	paddw	%xmm1, %xmm0
	psllw	$9, %xmm0
	paddw	%xmm1, %xmm0
	movsd	.LC31(%rip), %xmm1
	psrlw	$8, %xmm0
	addq	%rdx, %rdi
	leaq	tfsjson_powers(%rip), %rdx
	pmaddwd	%xmm3, %xmm0
	packssdw	%xmm0, %xmm0
	pmaddwd	%xmm2, %xmm0
	movq	%xmm0, %rax
	movsd	-8(%rdx,%r8,8), %xmm0
	comisd	%xmm1, %xmm0
	jnb	.L966
	cvttsd2siq	%xmm0, %rdx
.L967:
	imulq	%rdx, %rdi
	movl	%eax, %edx
	shrq	$32, %rax
	imulq	$100000000, %rdx, %rdx
	addq	%rdx, %rax
	movq	%rbp, %rdx
	addq	%rax, %rdi
	call	tfsjson_divide
	testl	%eax, %eax
	je	.L965
	cmpb	$45, (%r12)
	movsd	0(%rbp), %xmm0
	je	.L976
.L968:
	movsd	%xmm0, 0(%rbp)
	xorl	%eax, %eax
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 24
	popq	%rbp
	.cfi_def_cfa_offset 16
	popq	%r12
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L966:
	.cfi_restore_state
	subsd	%xmm1, %xmm0
	cvttsd2siq	%xmm0, %rdx
	btcq	$63, %rdx
	jmp	.L967
	.p2align 4,,10
	.p2align 3
.L976:
	xorpd	.LC28(%rip), %xmm0
	jmp	.L968
	.cfi_endproc
.LFE6513:
	.size	tfsjson_to_double_long, .-tfsjson_to_double_long
	.section	.text.tfsjson_to_double_medium,"ax",@progbits
	.p2align 4
	.type	tfsjson_to_double_medium, @function
tfsjson_to_double_medium:
.LFB6514:
	.cfi_startproc
	movq	(%rdi), %rax
	movl	12(%rdi), %edx
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	xorl	%r11d, %r11d
	movl	8(%rdi), %r9d
	movzbl	(%rax), %r10d
	cmpb	$45, %r10b
	sete	%r11b
	shrl	$4, %edx
	leal	-1(%rdx), %r8d
	movq	%r9, %rdx
	leaq	(%r11,%r8), %rcx
	subq	%rcx, %rdx
	leaq	-1(%rdx), %rbx
	cmpq	$7, %rbx
	ja	.L978
	leaq	-2(%r8), %rcx
	cmpq	$15, %rcx
	ja	.L979
	leaq	(%rax,%r11), %rcx
	cmpb	$46, (%rcx,%rdx)
	je	.L990
.L979:
	cmpq	$16, %r9
	jbe	.L981
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	jmp	tfsjson_to_double_generic
	.p2align 4,,10
	.p2align 3
.L978:
	.cfi_restore_state
	testq	%r8, %r8
	jne	.L979
	subq	$9, %rdx
	cmpq	$10, %rdx
	ja	.L979
	movq	%r9, %rdx
	leaq	(%rax,%r9), %rbx
	addq	%rcx, %rax
	subq	%r11, %rdx
	cmpq	$16, %rdx
	jle	.L983
	.p2align 4,,10
	.p2align 3
.L984:
	movzbl	(%rax), %edx
	leaq	(%r8,%r8,4), %rcx
	addq	$1, %rax
	leaq	-48(%rdx,%rcx,2), %r8
	movq	%rbx, %rdx
	subq	%rax, %rdx
	cmpq	$16, %rdx
	jg	.L984
	movabsq	$10000000000000000, %rcx
	imulq	%rcx, %r8
.L983:
	movabsq	$3472328296227680304, %r11
	movq	(%rax), %rcx
	xorq	%r11, %rcx
	xorq	-8(%rbx), %r11
	movq	%rcx, %rax
	movl	$16, %ecx
	movq	%r11, %xmm2
	subq	%rdx, %rcx
	sall	$3, %ecx
	salq	%cl, %rax
	movq	%rax, %xmm1
	punpcklqdq	%xmm2, %xmm1
	movdqa	%xmm1, %xmm0
	psllw	$2, %xmm0
	paddw	%xmm1, %xmm0
	psllw	$9, %xmm0
	paddw	%xmm1, %xmm0
	movdqa	.LC29(%rip), %xmm1
	psrlw	$8, %xmm0
	pmaddwd	%xmm1, %xmm0
	movdqa	.LC30(%rip), %xmm1
	packssdw	%xmm0, %xmm0
	pmaddwd	%xmm1, %xmm0
	movq	%xmm0, %rax
	movl	%eax, %edx
	shrq	$32, %rax
	imulq	$100000000, %rdx, %rdx
	addq	%r8, %rax
	addq	%rax, %rdx
	js	.L979
	pxor	%xmm0, %xmm0
	cvtsi2sdq	%rdx, %xmm0
	cmpb	$45, %r10b
	jne	.L986
	xorpd	.LC28(%rip), %xmm0
.L986:
	xorl	%eax, %eax
	movsd	%xmm0, (%rsi)
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L990:
	.cfi_restore_state
	movq	%r11, %rcx
	movq	(%rax,%r11), %rbx
	movabsq	$3472328296227680304, %r10
	subq	%r9, %rcx
	leaq	8(%r8,%rcx), %rcx
	xorq	%r10, %rbx
	sall	$3, %ecx
	salq	%cl, %rbx
	cmpq	$16, %r9
	ja	.L991
	cmpq	$9, %r8
	jbe	.L992
.L981:
	popq	%rbx
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	jmp	tfsjson_to_double_short
	.p2align 4,,10
	.p2align 3
.L992:
	.cfi_restore_state
	xorq	-8(%rax,%r9), %r10
	movl	$9, %eax
	movq	%rbx, %xmm1
	subq	%r8, %rax
	leal	0(,%rax,8), %ecx
	shrq	%cl, %r10
	movq	%r10, %xmm3
	punpcklqdq	%xmm3, %xmm1
	movdqa	%xmm1, %xmm0
	psllw	$2, %xmm0
	paddw	%xmm1, %xmm0
	psllw	$9, %xmm0
	paddw	%xmm1, %xmm0
	movdqa	.LC29(%rip), %xmm1
	psrlw	$8, %xmm0
	pmaddwd	%xmm1, %xmm0
	movdqa	.LC30(%rip), %xmm1
	packssdw	%xmm0, %xmm0
	pmaddwd	%xmm1, %xmm0
	movq	%xmm0, %rax
	pxor	%xmm0, %xmm0
	movl	%eax, %edx
	shrq	$32, %rax
	imulq	$100000000, %rdx, %rdx
	addq	%rdx, %rax
	cvtsi2sdq	%rax, %xmm0
	leaq	divisors.0(%rip), %rax
	divsd	(%rax,%r11,8), %xmm0
	jmp	.L986
.L991:
	movq	%rdx, %rcx
	movq	%rbx, %rdx
	popq	%rbx
	.cfi_def_cfa_offset 8
	jmp	tfsjson_to_double_long
	.cfi_endproc
.LFE6514:
	.size	tfsjson_to_double_medium, .-tfsjson_to_double_medium
	.section	.text.tfsjson_get_integer,"ax",@progbits
	.p2align 4
	.type	tfsjson_get_integer, @function
tfsjson_get_integer:
.LFB6505:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	movq	%rdx, %rbp
	pushq	%rbx
	.cfi_def_cfa_offset 24
	.cfi_offset 3, -24
	movq	%rsi, %rbx
	subq	$104, %rsp
	.cfi_def_cfa_offset 128
	movq	%fs:40, %rax
	movq	%rax, 88(%rsp)
	xorl	%eax, %eax
	leaq	8(%rsp), %rdx
	leaq	16(%rsp), %rsi
	call	tfsjson_number_text.constprop.0
	testq	%rax, %rax
	je	.L996
	movq	8(%rsp), %r8
	movq	%rax, %rsi
	cmpq	%rax, %r8
	je	.L996
	xorl	%eax, %eax
	cmpb	$45, (%rsi)
	sete	%al
	movl	%eax, 0(%rbp)
	movzbl	(%rsi), %eax
	subl	$43, %eax
	testb	$-3, %al
	je	.L997
.L1000:
	movabsq	$-3689348814741910323, %r9
	xorl	%edi, %edi
	cmpq	%r8, %rsi
	jb	.L998
	jmp	.L999
	.p2align 4,,10
	.p2align 3
.L1006:
	movl	%eax, %ecx
	movq	%rcx, %rdx
	notq	%rdx
	movq	%rdx, %rax
	mulq	%r9
	shrq	$3, %rdx
	cmpq	%rdi, %rdx
	jb	.L996
	leaq	(%rdi,%rdi,4), %rax
	addq	$1, %rsi
	leaq	(%rcx,%rax,2), %rdi
	cmpq	%rsi, %r8
	je	.L999
.L998:
	movzbl	(%rsi), %eax
	subl	$48, %eax
	cmpl	$9, %eax
	jbe	.L1006
.L996:
	movl	$-1, %eax
.L993:
	movq	88(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L1007
	addq	$104, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 24
	popq	%rbx
	.cfi_def_cfa_offset 16
	popq	%rbp
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L997:
	.cfi_restore_state
	addq	$1, %rsi
	cmpq	%rsi, %r8
	jne	.L1000
	jmp	.L996
	.p2align 4,,10
	.p2align 3
.L999:
	movq	%rdi, (%rbx)
	xorl	%eax, %eax
	jmp	.L993
.L1007:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6505:
	.size	tfsjson_get_integer, .-tfsjson_get_integer
	.section	.text.tfsjson_equal,"ax",@progbits
	.p2align 4
	.globl	tfsjson_equal
	.type	tfsjson_equal, @function
tfsjson_equal:
.LFB6503:
	.cfi_startproc
	endbr64
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movq	%rdi, 16(%rsp)
	movq	%rsi, 24(%rsp)
	movq	%rdx, 8(%rsp)
	testq	%rdi, %rdi
	je	.L1014
	testb	$1, 28(%rsp)
	jne	.L1011
	movl	24(%rsp), %esi
	movq	8(%rsp), %rcx
	xorl	%eax, %eax
	testl	%esi, %esi
	jne	.L1015
	jmp	.L1013
	.p2align 4,,10
	.p2align 3
.L1026:
	cmpb	(%rdi,%rax), %dl
	jne	.L1014
	addq	$1, %rax
	cmpq	%rax, %rsi
	je	.L1025
.L1015:
	movzbl	(%rcx,%rax), %edx
	testb	%dl, %dl
	jne	.L1026
.L1014:
	xorl	%eax, %eax
	addq	$40, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L1025:
	.cfi_restore_state
	addq	%rsi, %rcx
.L1013:
	xorl	%eax, %eax
	cmpb	$0, (%rcx)
	sete	%al
	addq	$40, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L1011:
	.cfi_restore_state
	leaq	16(%rsp), %rsi
	leaq	8(%rsp), %rdi
	leaq	tfsjson_compare_append(%rip), %rdx
	call	tfsjson_decode
	movq	8(%rsp), %rax
	testq	%rax, %rax
	je	.L1014
	cmpb	$0, (%rax)
	sete	%al
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	movzbl	%al, %eax
	ret
	.cfi_endproc
.LFE6503:
	.size	tfsjson_equal, .-tfsjson_equal
	.section	.text.tfsjson_to_uint64,"ax",@progbits
	.p2align 4
	.globl	tfsjson_to_uint64
	.type	tfsjson_to_uint64, @function
tfsjson_to_uint64:
.LFB6506:
	.cfi_startproc
	endbr64
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movq	%rsi, %rbx
	subq	$32, %rsp
	.cfi_def_cfa_offset 48
	movq	%fs:40, %rax
	movq	%rax, 24(%rsp)
	xorl	%eax, %eax
	leaq	12(%rsp), %rdx
	leaq	16(%rsp), %rsi
	call	tfsjson_get_integer
	testl	%eax, %eax
	jne	.L1032
	movl	12(%rsp), %ecx
	movq	16(%rsp), %rdx
	testl	%ecx, %ecx
	jne	.L1034
.L1029:
	movq	%rdx, (%rbx)
.L1027:
	movq	24(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L1035
	addq	$32, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L1034:
	.cfi_restore_state
	testq	%rdx, %rdx
	je	.L1029
.L1032:
	movl	$-1, %eax
	jmp	.L1027
.L1035:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6506:
	.size	tfsjson_to_uint64, .-tfsjson_to_uint64
	.section	.text.tfsjson_to_int64,"ax",@progbits
	.p2align 4
	.globl	tfsjson_to_int64
	.type	tfsjson_to_int64, @function
tfsjson_to_int64:
.LFB6507:
	.cfi_startproc
	endbr64
	pushq	%rbx
	.cfi_def_cfa_offset 16
	.cfi_offset 3, -16
	movq	%rsi, %rbx
	subq	$32, %rsp
	.cfi_def_cfa_offset 48
	movq	%fs:40, %rax
	movq	%rax, 24(%rsp)
	xorl	%eax, %eax
	leaq	12(%rsp), %rdx
	leaq	16(%rsp), %rsi
	call	tfsjson_get_integer
	testl	%eax, %eax
	jne	.L1045
	movl	12(%rsp), %ecx
	movq	16(%rsp), %rdx
	testl	%ecx, %ecx
	jne	.L1049
	testq	%rdx, %rdx
	js	.L1045
.L1041:
	movq	%rdx, (%rbx)
.L1036:
	movq	24(%rsp), %rdx
	subq	%fs:40, %rdx
	jne	.L1050
	addq	$32, %rsp
	.cfi_remember_state
	.cfi_def_cfa_offset 16
	popq	%rbx
	.cfi_def_cfa_offset 8
	ret
	.p2align 4,,10
	.p2align 3
.L1049:
	.cfi_restore_state
	movabsq	$-9223372036854775808, %rcx
	cmpq	%rdx, %rcx
	jb	.L1045
	movq	%rdx, %rcx
	movl	$0, %edx
	negq	%rcx
	cmovne	%rcx, %rdx
	jmp	.L1041
	.p2align 4,,10
	.p2align 3
.L1045:
	movl	$-1, %eax
	jmp	.L1036
.L1050:
	call	__stack_chk_fail@PLT
	.cfi_endproc
.LFE6507:
	.size	tfsjson_to_int64, .-tfsjson_to_int64
	.section	.text.tfsjson_to_double,"ax",@progbits
	.p2align 4
	.globl	tfsjson_to_double
	.type	tfsjson_to_double, @function
tfsjson_to_double:
.LFB6515:
	.cfi_startproc
	endbr64
	cmpl	$15, 12(%rdi)
	jbe	.L1052
	cmpl	$8, 8(%rdi)
	ja	.L1053
	jmp	tfsjson_to_double_short
	.p2align 4,,10
	.p2align 3
.L1052:
	jmp	tfsjson_to_double_generic
	.p2align 4,,10
	.p2align 3
.L1053:
	jmp	tfsjson_to_double_medium
	.cfi_endproc
.LFE6515:
	.size	tfsjson_to_double, .-tfsjson_to_double
	.section	.text.tfsjson_to_bool,"ax",@progbits
	.p2align 4
	.globl	tfsjson_to_bool
	.type	tfsjson_to_bool, @function
tfsjson_to_bool:
.LFB6517:
	.cfi_startproc
	endbr64
	movl	8(%rdi), %eax
	subl	$4, %eax
	cmpl	$1, %eax
	ja	.L1055
	imull	$-132627, %eax, %ecx
	movq	(%rdi), %rdx
	leal	1702195828(%rcx), %r8d
	movl	%eax, %ecx
	cmpl	(%rdx,%rcx), %r8d
	je	.L1059
.L1055:
	jmp	tfsjson_to_bool_generic
	.p2align 4,,10
	.p2align 3
.L1059:
	movsbl	(%rdx), %ecx
	movl	%eax, %edx
	negl	%edx
	andl	$-14, %edx
	addl	$116, %edx
	cmpl	%edx, %ecx
	jne	.L1055
	xorl	$1, %eax
	movl	%eax, (%rsi)
	xorl	%eax, %eax
	ret
	.cfi_endproc
.LFE6517:
	.size	tfsjson_to_bool, .-tfsjson_to_bool
	.section	.rodata
	.align 16
	.type	divisors.0, @object
	.size	divisors.0, 16
divisors.0:
	.long	0
	.long	1100470148
	.long	0
	.long	-1047013500
	.align 16
	.type	signs.1, @object
	.size	signs.1, 16
signs.1:
	.long	0
	.long	1072693248
	.long	0
	.long	-1074790400
	.type	types.2, @object
	.size	types.2, 4
types.2:
	.string	"\n\f\n"
	.align 16
	.type	texts.3, @object
	.size	texts.3, 20
texts.3:
	.string	"alse"
	.string	"null"
	.string	"true"
	.string	""
	.zero	4
	.align 32
	.type	types.4, @object
	.size	types.4, 256
types.4:
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\003"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\004"
	.string	""
	.string	"\004\004\004\004\004\004\004\004\004\004"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\002"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\005"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\006"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\005"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\001"
	.string	""
	.string	""
	.string	""
	.string	""
	.zero	127
	.type	bom.5, @object
	.size	bom.5, 4
bom.5:
	.string	"\357\273\277"
	.align 32
	.type	tfsjson_powers, @object
	.size	tfsjson_powers, 184
tfsjson_powers:
	.long	0
	.long	1072693248
	.long	0
	.long	1076101120
	.long	0
	.long	1079574528
	.long	0
	.long	1083129856
	.long	0
	.long	1086556160
	.long	0
	.long	1090021888
	.long	0
	.long	1093567616
	.long	0
	.long	1097011920
	.long	0
	.long	1100470148
	.long	0
	.long	1104006501
	.long	536870912
	.long	1107468383
	.long	-402653184
	.long	1110919286
	.long	-1577058304
	.long	1114446484
	.long	-448790528
	.long	1117925532
	.long	512753664
	.long	1121369284
	.long	640942080
	.long	1124887541
	.long	937459712
	.long	1128383353
	.long	-2049400832
	.long	1131820119
	.long	1733216256
	.long	1135329645
	.long	1620131072
	.long	1138841828
	.long	2025163840
	.long	1142271773
	.long	-689770672
	.long	1145772772
	.long	105764242
	.long	1149300943
	.align 32
	.type	tfsjson_escapes, @object
	.size	tfsjson_escapes, 256
tfsjson_escapes:
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"/"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\\"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\b"
	.string	""
	.string	""
	.string	"\f"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	"\n"
	.string	""
	.string	""
	.string	"\r"
	.string	"\t"
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.string	""
	.zero	127
	.local	tfsjson_known
	.comm	tfsjson_known,4,4
	.section	.rodata.cst16,"aM",@progbits,16
	.align 16
.LC0:
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.byte	10
	.align 16
.LC1:
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.byte	32
	.align 16
.LC2:
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.byte	9
	.align 16
.LC3:
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.align 16
.LC4:
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.byte	92
	.align 16
.LC5:
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.byte	34
	.set	.LC17,.LC1
	.align 16
.LC18:
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.byte	80
	.align 16
.LC19:
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.byte	-119
	.section	.rodata.cst8,"aM",@progbits,8
	.align 8
.LC20:
	.long	-1
	.long	16
	.section	.rodata.cst32,"aM",@progbits,32
	.align 32
.LC23:
	.byte	-1
	.byte	-1
	.byte	34
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	92
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	34
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	92
	.byte	-1
	.byte	-1
	.byte	-1
	.align 32
.LC24:
	.byte	32
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	9
	.byte	10
	.byte	-1
	.byte	-1
	.byte	13
	.byte	-1
	.byte	-1
	.byte	32
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	9
	.byte	10
	.byte	-1
	.byte	-1
	.byte	13
	.byte	-1
	.byte	-1
	.section	.rodata.cst8
	.align 8
.LC25:
	.long	0
	.long	6
	.align 8
.LC27:
	.long	-1
	.long	2146435071
	.section	.rodata.cst16
	.align 16
.LC28:
	.long	0
	.long	-2147483648
	.long	0
	.long	0
	.align 16
.LC29:
	.value	100
	.value	1
	.value	100
	.value	1
	.value	100
	.value	1
	.value	100
	.value	1
	.align 16
.LC30:
	.value	10000
	.value	1
	.value	10000
	.value	1
	.value	10000
	.value	1
	.value	10000
	.value	1
	.section	.rodata.cst8
	.align 8
.LC31:
	.long	0
	.long	1138753536
	.ident	"GCC: (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0"
	.section	.note.GNU-stack,"",@progbits
	.section	.note.gnu.property,"a"
	.align 8
	.long	1f - 0f
	.long	4f - 1f
	.long	5
0:
	.string	"GNU"
1:
	.align 8
	.long	0xc0000002
	.long	3f - 2f
2:
	.long	0x3
3:
	.align 8
4:
