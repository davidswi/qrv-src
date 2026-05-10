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
/
/ _xfer_fault_handler.S
/	Routines for error handling for msg xfer
/

/ handlers defined in this module are used to handle errors when the called function
/ does not reserve any registers in stack

	#include "asmoff.def"
	#include "util.ah"

	.global xfer_dst_handlers
	.global xfer_src_handlers

	.global xfer_fault_handlers
	.global xfer_async_handlers

	.extern	xfer_restart
	.extern	xfer_async_restart

	.data
xfer_dst_handlers:
	.long	_xfer_dst_fault_jmp
	.long	xfer_restart

xfer_src_handlers:
	.long	_xfer_src_fault_jmp
	.long	xfer_restart

xfer_fault_handlers:
	.long	_xfer_dst_fault_jmp
	.long	0

xfer_async_handlers:
	.long	_xfer_src_fault_jmp
	.long	xfer_async_restart

	.text
	.global _xfer_dst_fault_jmp

 /
 / int _xfer_dst_fault_jmp(THREAD *thp, CPU_REGISTERS *regs, unsigned flags)
 /
 /	handler for dst fault in msg xfer
 /
 _xfer_dst_fault_jmp:
	/ see what fault it is
	movl	$XFER_DST_FAULT,%eax
	testl	$X86_FAULT_WRITE,12(%esp)	/ 4+8
	je		1f
	movl	$XFER_SRC_FAULT,%eax
	jmp		1f


 /
 / int _xfer_src_fault_jmp(THREAD *thp, CPU_REGISTERS *regs, unsigned flags)
 /
 / handler for src fault in msg xfer
 /
 _xfer_src_fault_jmp:
	/ see what fault it is
	movl	$XFER_DST_FAULT,%eax
	testl	$X86_FAULT_WRITE,12(%esp)	/ 4+8
	jne		1f
	movl	$XFER_SRC_FAULT,%eax
1:
	/ restore regs
	movl	8(%esp),%edx	/ *regs
	movl	REG_EBP(%edx),%ebp
	movl	REG_EBX(%edx),%ebx
	movl	REG_ESI(%edx),%esi
	movl	REG_EDI(%edx),%edi
	movl	REG_EBP+4(%edx),%esp
	addl	$12,%esp
	ret

	.type _xfer_dst_fault_jmp,@function
	.size _xfer_dst_fault_jmp,.-_xfer_dst_fault_jmp
	.type _xfer_src_fault_jmp,@function
	.size _xfer_src_fault_jmp,.-_xfer_dst_fault_jmp


