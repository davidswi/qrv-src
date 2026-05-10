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
	.extern	kdebug_path_callout

	/ Handle transitions from outside the kernel into a kernel routine.
	/ These routines are optionaly brought in for kernel debugging.

	.globl	outside_kdebug_path

	.text

outside_kdebug_path:	/proc	near
	jmp	*kdebug_path_callout
/outside_kdebug_path	endp
