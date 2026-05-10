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

/**
 * \brief Execute a given function in supervisor level.
 */
int kdecl ker_ring0(tThread * act, struct kerargs_ring0 *kap)
{

    if ((act->process->flags & QRV_FLG_PROC_RING0) == 0) {
        return EPERM;
    }

    (*kap->func) (kap->arg);
    return ENOERROR;
}

/*
 * This is used for async_flags processing in the SMP kernel
 */
int kdecl ker_nop(tThread * act, struct kerargs_null *kap)
{
    return ENOERROR;
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(ker_ring0);
EXPORT_SYMBOL(ker_nop);
#endif
