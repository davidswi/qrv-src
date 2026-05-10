/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: Apache-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */


/*
 *  riscv/cpu.h
 *

 */

#ifndef __RISCV_CPU_H_INCLUDED
#define __RISCV_CPU_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __RISCV_CONTEXT_H_INCLUDED
#include <arch/context.h>
#endif

#define RISCV_STRINGNAME	"riscv"

/*
 * Exception vector offsets
 */
#define RISCV_EXC_FOO	0

#endif                          /* __RISCV_CPU_H_INCLUDED */
