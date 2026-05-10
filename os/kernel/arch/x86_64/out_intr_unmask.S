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
	.extern	interrupt_unmask_vector

	/ Handle transitions from outside the kernel into a kernel routine.

	.globl	outside_intr_unmask

	.text

outside_intr_unmask:	/proc	near
	mov	4(%esp),%eax			/ grab interrupt vector
	mov	8(%esp),%edx			/ grab interrupt id
	jmp	interrupt_unmask_vector/ for register calling conventions
/outside_intr_unmask	endp
