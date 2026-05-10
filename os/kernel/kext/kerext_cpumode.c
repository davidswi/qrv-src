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
 * Change the power management mode for the CPU.
 */

static void cpumode(void *mode)
{
    /* QRV-OS has no callouts — power management is NYI */
    lock_kernel();
    SETKSTATUS(get_active_thread(get_cpunum()), ENOSYS);
}


int SysCpumode(int mode)
{
    return (int)__Ring0(cpumode, (void *)(intptr_t) mode);
}

#include "ksymtab.h"
EXPORT_SYMBOL(SysCpumode);
