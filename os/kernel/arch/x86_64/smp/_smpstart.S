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
#include	"asmoff.def"

/
/ Start an application processor.

/
/	extrn	init_smp
/	extrn	startup_stack

	.text

	.globl	_smpstart

_smpstart:
	cmpl	$256,%eax
	jae		1f
	// If EAX has a value <= 256, the startup was a new one that passes
	// the CPU number in EAX.
	movl	%eax,startup_cpunum
1:
	movw	%ds,%ax
	movw	%ax,%ss
	mov		$startup_stack+STARTUP_STACK_SIZE-STACK_INITIAL_CALL_CONVENTION_USAGE,%esp
	cld
	jmp		init_smp
