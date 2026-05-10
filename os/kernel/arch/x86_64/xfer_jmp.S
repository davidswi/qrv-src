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
	.globl	xfer_setjmp
	.globl	xfer_longjmp

#include "asmoff.def"

	.text

xfer_setjmp:
	mov	4(%esp),%eax		/ Get arg from stack
	mov	%edi,REG_EDI(%eax)
	mov	%esi,REG_ESI(%eax)
	mov	%ebp,REG_EBP(%eax)
	mov	%ebx,REG_EBX(%eax)
	pop	REG_EIP(%eax)
	mov	%esp,REG_ESP(%eax)
	push	REG_EIP(%eax)
	sub	%eax,%eax
	ret

xfer_longjmp:
	pop	%edx
	pop	%edx
	pop	%eax
	pop	%ecx
	mov	REG_ESP(%edx),%esp
	push	REG_EIP(%edx)
	or	%eax,%eax
	jne	ret_ok
	inc	%eax
ret_ok:
	mov	REG_EDI(%edx),%edi
	mov	REG_ESI(%edx),%esi
	mov	REG_EBP(%edx),%ebp
	mov	REG_EBX(%edx),%ebx
	ret
