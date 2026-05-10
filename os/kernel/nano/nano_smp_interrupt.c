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

//
// Syncronize all the controller mask states on an SMP system that need
// it. A controller (e.g. MIPS) that has per CPU registers is expected
// to keep a global state in memory. A mask (or unmask) callout with
// a -1 vector number is a request to synchronize with that global
// state.
//
void rdecl interrupt_smp_sync(unsigned flag)
{
    struct intrinfo_entry *iip;
    unsigned i;

    CPU_SLOCK_LOCK(&intr_slock);
    iip = intrinfoptr;
    for (i = 0; i < intrinfo_num; ++i, ++iip) {
        if (iip->flags & flag) {
            (void) iip->mask(_syspage_ptr, -1);
        }
    }
    CPU_SLOCK_UNLOCK(&intr_slock);
}
