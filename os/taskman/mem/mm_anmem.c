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



int anmem_create(tPathMgrObject * obp, void *extra)
{
    (void)extra;

    obp->mem.mm.restriction = restrict_user;
    obp->mem.mm.pmem_cache = &obp->mem.mm.pmem;
    return EOK;
}

int anmem_done(tPathMgrObject * obp)
{
    if (obp->mem.mm.refs != NULL)
        return 0;
    if (obp->mem.mm.pmem != NULL) {
#ifndef NDEBUG
        // We can't lock since the aspace might be
        // being destroyed and the __tls()->owner for mutex acquisition will
        // not get the right value, so we turn on the MM_MEM_SKIPLOCKCHECK
        // to prevent crash()'s. It's safe since nobody else is
        // referencing this object.
        obp->mem.mm.flags |= MM_MEM_SKIPLOCKCHECK;
#endif
        memobj_pmem_del_len(obp, 0, (uint64_t)obp->mem.mm.size);
    }
    return 1;
}


size_t anmem_name(tPathMgrObject * obp, size_t max, char *name)
{
    return 0;
}


off64_t anmem_offset(tPathMgrObject * obp, uintptr_t va, size_t size)
{
    uintptr_t end = va + size;

    VERIFY_OBJ_LOCK(obp);
    //RUSH2: Using the vaddr as the offset won't work once we
    //RUSH2: start supporting /proc/<pid>/as, since the pmem for the
    //RUSH2: va might still be mapped via another process.
    //RUSH2: When we switch, have to deal with demand paging somehow.
    //RUSH2: Maybe keep the offset, but create multiple anon objects instead?

    //RUSH2: There is code in ms_unmap() (pageman_munmap.c) that assumes that
    //RUSH2: there's only one anonymous object and that anmem_offset()
    //RUSH2: returns the same offset every time we pass in the same 'va'
    //RUSH2: (the code for freeing the preallocated ~demand paging, MAP_PRIVATE
    //RUSH2: privatize() memory). If those assumptions change, we have
    //RUSH2: to modify that code. Ditto with privatize() in mm_reference.c
    if (end > (uintptr_t)obp->mem.mm.size)
        obp->mem.mm.size = (off64_t)end;
    return (off64_t)va;
}


void anmem_unoffset(tPathMgrObject * obp, off64_t off, size_t size)
{
    VERIFY_OBJ_LOCK(obp);

    //RUSH2: nothing to do right now. See above.
    //RUSH2: Might turn out better passing the va in, rather than the offset.
}
