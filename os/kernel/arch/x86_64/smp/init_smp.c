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
#include <unistd.h>

void
init_smp() {
	//
	// We're back in the kernel, with a sideway dive
	//
	set_inkernel(INKERNEL_NOW|INKERNEL_LOCK);

	//nohalt = 1;

	init_cpu();

	// This will return through the kernel and idle will be running!
	set_inkernel(0);
	ker_start();
}


