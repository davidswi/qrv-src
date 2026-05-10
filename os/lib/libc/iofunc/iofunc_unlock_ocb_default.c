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

#include <stdlib.h>
#include <stddef.h>
#include <sys/iofunc.h>

int iofunc_unlock_ocb_default(resmgr_context_t *ctp, void *reserved, iofunc_ocb_t *ocb)
{
    int (*attr_unlock)(iofunc_attr_t *);
    iofunc_funcs_t *funcs;

    if (ocb->attr->mount == NULL || (funcs = ocb->attr->mount->funcs) == NULL
        || funcs->nfuncs < (offsetof(iofunc_funcs_t, attr_unlock) / sizeof(void *))
        || funcs->attr_lock == NULL || (attr_unlock = funcs->attr_unlock) == NULL) {
        attr_unlock = iofunc_attr_unlock;
    }

    return (*attr_unlock) (ocb->attr);
}
