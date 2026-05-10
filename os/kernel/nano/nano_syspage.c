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


int rdecl within_syspage(uintptr_t vaddr, unsigned size)
{
    uintptr_t end = vaddr + size - 1;

    if (end <= vaddr)
        return 0;
    if (vaddr < (uintptr_t) privateptr->user_syspageptr)
        return 0;
    if (end > ((uintptr_t) privateptr->user_syspageptr + _syspage_ptr->total_size - 1))
        return 0;
    return 1;
}
