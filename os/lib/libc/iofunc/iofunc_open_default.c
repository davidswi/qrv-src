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

int iofunc_open_default(resmgr_context_t *ctp, io_open_t *msg, iofunc_attr_t *attr,
                        void *extra)
{
    int (*attr_lock)(iofunc_attr_t *),(*attr_unlock)(iofunc_attr_t *);
    iofunc_funcs_t *funcs;
    int status;

    if (attr->mount == NULL || (funcs = attr->mount->funcs) == NULL
        || funcs->nfuncs < (offsetof(iofunc_funcs_t, attr_unlock) / sizeof(void *))
        || (attr_lock = funcs->attr_lock) == NULL
        || (attr_unlock = funcs->attr_unlock) == NULL) {
        attr_lock = iofunc_attr_lock, attr_unlock = iofunc_attr_unlock;
    }

    (void) (*attr_lock) (attr);

    if ((status = iofunc_open(ctp, msg, attr, 0, 0)) != EOK) {
        (void) (*attr_unlock) (attr);
        return status;
    }

    if ((status = iofunc_ocb_attach(ctp, msg, 0, attr, 0)) != EOK) {
        (void) (*attr_unlock) (attr);
        return status;
    }

    (void) (*attr_unlock) (attr);
    return EOK;
}
