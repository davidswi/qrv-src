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

int pageman_validate(tProcess * prp, uintptr_t vaddr, size_t len, int flags)
{
    tAddress *adp;
    int r;
    struct map_set ms;
    struct mm_map *mm;
    struct mm_map *next;
    uintptr_t end;

    adp = prp->memory;
    end = vaddr + len - 1;

    if (flags & VV_RANGE) {
#if defined(CPU_GBL_VADDR_START)
        if ((end < vaddr) ||
            ((vaddr < adp->map.start) || (end > adp->map.end)) &&
            ((vaddr < CPU_GBL_VADDR_START) || (end > CPU_GBL_VADDR_END))) {
#else
        if ((end < vaddr) || (vaddr < adp->map.start) || (end > adp->map.end)) {
#endif
            // If VV_MAPPED is off, we're doing munmap(), which wants EINVAL
            return (flags & VV_MAPPED) ? ENOMEM : EINVAL;
        }
    }

    if (!(flags & VV_MAPPED))
        return EOK;

    r = map_isolate(&ms, &adp->map, vaddr, len, MI_NONE);
    if (r != EOK)
        goto fail1;

    r = ENOMEM;                 // Assume something's going to mess up
    mm = ms.first;
    if (mm == NULL)
        goto fail2;
    if ((vaddr < mm->start) || (end > ms.last->end))
        goto fail2;

    for (;;) {
        // Attempting to fiddle with the system page address.
        // No-no unless we're terminating.
        if ((mm->extra_flags & EXTRA_FLAG_SPECIAL) && !(prp->flags & QRV_FLG_PROC_TERMING)) {
            goto fail2;
        }
        if (mm == ms.last)
            break;
        next = mm->next;
        if ((mm->end + 1) != next->start)
            goto fail2;
        mm = next;
    }

    r = EOK;                    // Everything's good
  fail2:
    map_coalese(&ms);
  fail1:
    return r;
}


