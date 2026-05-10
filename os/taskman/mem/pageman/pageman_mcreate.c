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
#include <spawn.h>

int pageman_mcreate(tProcess * prp)
{
    tAddress *adp;
    tPathMgrObject *anon;
    int r;
    uintptr_t end;
#if CPU_USER_VADDR_START == 0
    struct map_set ms;
    struct map_set repl;
#endif

    r = ENOMEM;                 // Start by assuming out of memory.
    adp = _scalloc(sizeof(*adp));
    if (adp == NULL)
        return ENOMEM;
    adp->owner = prp;

    anon = object_create(OBJECT_MEM_ANON, adp, prp);

    if (anon == NULL)
        goto fail1;
    adp->anon = pathmgr_object_clone(anon);
    // Nip off a couple of the vaddrs at the end to use as a last chance
    // area for temp mappings. See mm_temp_map.c for details.
    end = CPU_USER_VADDR_END - __PAGESIZE;
    r = map_init(&adp->map, CPU_USER_VADDR_START, end);
    if (r != EOK)
        goto fail2;
#if CPU_USER_VADDR_START == 0
    // pre-allocate the zero vaddr so user doesn't get it from a mmap()
    // unless he explicitly asks for it.

    r = map_create(&ms, &repl, &adp->map, 0, __PAGESIZE, 0, MAP_FIXED);
    if (r != EOK)
        goto fail3;
    r = map_add(&ms);
    if (r != EOK)
        goto fail4;
    adp->rlimit.vmem = __PAGESIZE;
#endif
    prp->memory = adp;
    r = cpu_pageman_mcreate(prp);
    if (r != EOK)
        goto fail5;

    return EOK;

  fail5:
    prp->memory = NULL;

#if CPU_USER_VADDR_START == 0
    map_remove(&ms);

  fail4:
    map_destroy(&ms);

  fail3:
#endif
    (void) map_fini(&adp->map);

  fail2:
    pathmgr_object_done(anon);

  fail1:
    return r;
}


