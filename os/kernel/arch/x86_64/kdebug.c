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

#include "externs.h"

/*
 * kdebug_callout
 *
 * It's a wrapper for the kdebug_enter call. It's called
 * when an exception occurred in kernel context.
 */
unsigned rdecl
kdebug_callout(unsigned sigcode, CPU_REGISTERS *reg) {
	return kdebug_enter((sigcode & SIGCODE_INTR) ? aspaces_prp[get_cpunum()] : 0, sigcode, reg);
}


