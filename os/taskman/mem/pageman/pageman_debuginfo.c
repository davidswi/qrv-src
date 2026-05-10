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

int pageman_debuginfo(tProcess * prp, struct _mem_debug_info *info)
{
    struct map_set ms;
    struct mm_map *mm;
    struct mm_object_ref *or;
    tPathMgrObject *obp;
    int r;

    r = map_isolate(&ms, &prp->memory->map, info->vaddr, info->size, MI_NONE);
    if (r == EOK) {
        mm = ms.first;
        if (mm != NULL) {
            if (mm->mmap_flags & MAP_ELF) {
                or = mm->obj_ref;
                if (or != NULL) {
                    //RUSH3: Do we actually need to store this?
                    //RUSH3: It just appears to be used by the old pageman_mapinfo().
                    mm->reloc = (intptr_t)(info->vaddr - info->old_vaddr);
                    obp = or->obp;
                    if (obp->hdr.type == OBJECT_MEM_FD) {
                        (void) memmgr_fd_setname(obp, info->path);
                    }
                }
            }
        }
        map_coalese(&ms);
    }
    return r;
}


