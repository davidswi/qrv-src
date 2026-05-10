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

#include "pageman.h"

// These routines only get used by pageman_mmap() and pageman_munmap()
// if we're on a CPU where CPU_SYSTEM_PADDR_MUST == 0


void sysaddr_map(void *d)
{
    struct mm_pte_manipulate *data = d;
    uintptr_t va;

    KerextLock();
    va = cpu_sysvaddr_find(va_rover, data->end);
    if (va != VA_INVALID) {
        va_rover = va + (size_t) data->end;
        if (pte_map(NULL, va, va_rover - 1, (int)data->prot, NULL, data->paddr, 0) != EOK) {
            va = VA_INVALID;
        }
    }
    data->start = va;
}
