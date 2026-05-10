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


int pageman_mprotect(tProcess * prp, uintptr_t vaddr, size_t len, int prot)
{
    tAddress *as;
    int r;
    struct map_set ms;
    struct mm_map *mm;
    unsigned old;
    unsigned cache_flags;
    struct mm_object_ref *or;
    tPathMgrObject *obp;
    uintptr_t end_vaddr;

    as = prp->memory;
    r = map_isolate(&ms, &as->map, vaddr, len, MI_SPLIT);
    if (r != EOK)
        goto fail1;
//START KLUDGE
    // We need to check the vaddr for being page aligned, but only
    // if MAP_ELF isn't on. See memmgr_ctrl.c where it calls
    // memmgr.mprotect for details.
    if (!(ms.first->mmap_flags & MAP_ELF) && (mm_flags & MM_FLAG_ENFORCE_ALIGNMENT)) {
        if (ADDR_OFFSET(vaddr) != 0) {
            r = EINVAL;
            goto fail2;
        }
    }
//END KLUDGE

    proc_lock_owner_mark(prp);

    end_vaddr = ms.last->end;
    mm = ms.first;
    for (;;) {
        if ((mm->extra_flags & EXTRA_FLAG_RDONLY) && (prot & PROT_WRITE)) {
            r = EACCES;
            goto fail2;
        }
        or = mm->obj_ref;
        if (or != NULL) {
            obp = or->obp;
            old = mm->mmap_flags & PROT_MASK;
            if (old != prot) {
                mm->mmap_flags = (mm->mmap_flags & ~(unsigned)PROT_MASK) | (unsigned)prot;
                /*
                 * Permission-only change: use pte_prot() which issues
                 * PTE_OP_PROT — preserves the existing physical address
                 * in each PTE and only updates permission bits.
                 *
                 * The old code used memory_reference() → pte_map() which
                 * issues PTE_OP_MAP and overwrites the PTE with whatever
                 * paddr happens to be in the walk data (stale/wrong),
                 * corrupting user page mappings.
                 */
                r = pte_prot(as, mm->start, mm->end, mm->mmap_flags, obp);
                if (r != EOK)
                    goto fail2;
                //RUSH3: Can these be moved into memory_reference()?
                cache_flags = 0;
                if (!(old & PROT_NOCACHE) && (prot & PROT_NOCACHE)) {
                    cache_flags |= MS_SYNC | MS_INVALIDATE;
                    if (old & PROT_EXEC) {
                        cache_flags |= MS_INVALIDATE_ICACHE;
                    }
                }
                if ((old & PROT_WRITE) && (prot & PROT_EXEC)) {
                    cache_flags |= MS_INVALIDATE_ICACHE;
                }
                (void)cache_flags;
            }
        }
        if (mm->end >= end_vaddr)
            break;
        mm = mm->next;
    }
  fail2:
    map_coalese(&ms);
  fail1:
    return r;
}
