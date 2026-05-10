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
	.extern	startup_stack
	.extern	startup_entry
	.extern	bootstrap

	.globl	_cstart_
	.globl	_start

#include	"asmoff.def"

	.text

.long	IFS_BOOTSTRAP_SIGNATURE
.long	bootstrap
_cstart_:
_start:
	movw	%ds,%ax
	movw	%ax,%ss
	mov		$startup_stack+STARTUP_STACK_SIZE-STACK_INITIAL_CALL_CONVENTION_USAGE,%esp
	cld
	push	%edi	/ syspage is passed in EDI
	call	startup_entry	/ never returns
