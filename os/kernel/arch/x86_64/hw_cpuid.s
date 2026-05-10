/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */
	.file	"cpuid.c"
	.version	"01.01"
gcc2_compiled.:
.text
	.align 4
.globl hw_cpuid
	.type	 hw_cpuid,@function
hw_cpuid:
	pushl %ebp
	movl %esp,%ebp
	subl $12,%esp
	pushl %edi
	pushl %esi
	pushl %ebx
	movl 12(%ebp),%esi
	movl 16(%ebp),%edi
	movl 8(%ebp),%eax
/APP
	pushfl
	popl   %ebx
	movl   %ebx, %ecx
	xorl   $0x00200000,%ecx
	pushl  %ecx
	popfl
	pushfl
	popl   %ebx
	cmpl   %ebx, %ecx
	je     1f
	xorl   %eax, %eax
	jmp    2f
	1:
	cpuid
	mov	%edx, -4(%ebp)
	orl    %esi, %esi
	jz     2f
	movl   %ebx, 0(%esi)
	movl   %edx, 4(%esi)
	movl   %ecx, 8(%esi)
	2:
/NO_APP
	movl %eax,%esi
	testl %edi,%edi
	je .L3
	movl -4(%ebp),%eax
	movl %eax,(%edi)
.L3:
	movl %esi,%eax
	popl %ebx
	popl %esi
	popl %edi
	leave
	ret
.Lfe1:
	.size	 hw_cpuid,.Lfe1-hw_cpuid
	.ident	"GCC: (GNU) 2.95.3 20010315 (release)"
