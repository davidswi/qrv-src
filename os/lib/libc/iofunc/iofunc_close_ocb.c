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
#include <unistd.h>
#include <errno.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_close_ocb(resmgr_context_t *ctp, iofunc_ocb_t *ocb, iofunc_attr_t *attr)
{
    register iofunc_mount_t *mountp;
    register iofunc_funcs_t *funcs;
    void (*ocb_free)(iofunc_ocb_t * ocb);
    int (*attr_lock)(iofunc_attr_t * attr);
    int (*attr_unlock)(iofunc_attr_t * attr);

    if ((mountp = attr->mount) != NULL && (funcs = mountp->funcs) != NULL) {
        if (funcs->nfuncs < (offsetof(iofunc_funcs_t, attr_unlock) / sizeof(void *))
            || (attr_lock = funcs->attr_lock) == NULL
            || (attr_unlock = funcs->attr_unlock) == NULL) {
            attr_lock = iofunc_attr_lock, attr_unlock = iofunc_attr_unlock;
        }
        if (funcs->nfuncs < (offsetof(iofunc_funcs_t, ocb_free) / sizeof(void *))
            || (ocb_free = funcs->ocb_free) == NULL) {
            ocb_free = iofunc_ocb_free;
        }
    } else {
        attr_lock = iofunc_attr_lock, attr_unlock = iofunc_attr_unlock;
        ocb_free = iofunc_ocb_free;
    }

    (void) (*attr_lock) (attr);

    (void) iofunc_ocb_detach(ctp, ocb);
    (*ocb_free) (ocb);

    (void) (*attr_unlock) (attr);

    return EOK;
}
