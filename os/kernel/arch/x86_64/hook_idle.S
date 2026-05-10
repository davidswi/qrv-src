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

	/ Handle calling a hook routine from in the kernel

	/;
	/; void hook_idle(struct timespec *, struct qtime_entry *, INTERRUPT *)
	/;

	.globl	hook_idle

	.text

hook_idle:	/proc	near
	mov	12(%esp),%eax				/ get INTERRUPT pointer
	mov	INTR_HANDLER(%eax),%eax	/ get hook routine address
	jmp	*%eax						/ and go to it
/hook_idle	endp
