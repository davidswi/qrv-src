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

int pageman_memobj_phys(tPathMgrObject * obp, paddr_t pa)
{
    struct pa_quantum *pq;
    int r;

    pq = pa_alloc_fake(pa, (paddr_t)obp->mem.mm.size);
    if (pq == NULL)
        return ENOMEM;
    r = memobj_pmem_add_pq(obp, 0, pq);
    if (r != EOK) {
        pa_free_fake(pq);
    }
    return r;
}
