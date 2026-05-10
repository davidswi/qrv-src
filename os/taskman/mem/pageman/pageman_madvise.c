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

int pageman_madvise(tProcess * prp, uintptr_t vaddr, size_t len, int flags)
{
    int r;
    struct map_set ms;
    struct mm_map *mm;

    r = map_isolate(&ms, &prp->memory->map, vaddr, len, MI_SPLIT);
    if (r != EOK)
        return r;

    for (mm = ms.first; mm != ms.last->next; mm = mm->next) {
        mm->extra_flags = (mm->extra_flags & ~(unsigned)EXTRA_FLAG_MADV_MASK) | (unsigned)flags;
    }
    map_coalese(&ms);
    return EOK;
}
