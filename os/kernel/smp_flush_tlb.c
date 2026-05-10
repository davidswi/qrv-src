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

void rdecl smp_flush_tlb(void)
{
    int i;

    extern unsigned hart_ids[];
    for (i = 0; i < num_processors; ++i) {
        unsigned h = hart_ids[i];
        if ((h != get_cpunum()) && alives[h]) {
            SENDIPI(h, IPI_TLB_FLUSH);
        }
    }
}
