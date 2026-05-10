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

void pageman_mdestroy(tProcess * prp)
{
    tAddress *adp;

    if ((prp == NULL) || (prp->pid == SYSMGR_PID)) {
        crash();
    }
    adp = prp->memory;
    if (adp != NULL) {
        pathmgr_object_done(adp->anon);
        cpu_pageman_mdestroy(prp);
        (void) map_fini(&adp->map);
        prp->memory = NULL;
        _sfree(adp, sizeof(*adp));
    }
}


