/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stddef.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <share.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_ocb_attach(resmgr_context_t *ctp, io_open_t *msg, iofunc_ocb_t *ocb,
                      iofunc_attr_t *attr, const resmgr_io_funcs_t *io_funcs)
{
    unsigned                        sflag;
    iofunc_ocb_t                    *ocb2 = 0;
    iofunc_funcs_t                  *funcs = 0;

    if (!ocb) {
        iofunc_mount_t              *mountp;
        iofunc_ocb_t                *(*ocb_calloc)(resmgr_context_t *ctp,
                                                   iofunc_attr_t *attr);

        if ((mountp = attr->mount) && (funcs = mountp->funcs) &&
            funcs->nfuncs >= (offsetof(iofunc_funcs_t, ocb_calloc) /
                              sizeof(void *)) &&
            (ocb_calloc = funcs->ocb_calloc)) {
            ocb = ocb_calloc(ctp, attr);
        } else {
            ocb = iofunc_ocb_calloc(ctp, attr);
        }
        if (!(ocb2 = ocb)) {
            return errno;
        }
    }

    ocb->ioflag = (int32_t)(msg->connect.ioflag &
                  (~(unsigned)_IO_FLAG_MASK | msg->connect.access));
    ocb->sflag = msg->connect.sflag;
    ocb->flags = 0;
    ocb->offset = 0;
    ocb->attr = attr;

    if (resmgr_open_bind(ctp, ocb, io_funcs) == -1) {
        int             status = errno;

        if (ocb2) {
            void                    (*ocb_free)(iofunc_ocb_t *ocb);

            if (funcs &&
                funcs->nfuncs >= (offsetof(iofunc_funcs_t, ocb_free) /
                                  sizeof(void *)) &&
                (ocb_free = funcs->ocb_free)) {
                ocb_free(ocb);
            } else {
                iofunc_ocb_free(ocb);
            }
        }
        return status;
    }

    if (ocb->ioflag & _IO_FLAG_WR) {
        attr->wcount++;
    }

    if (ocb->ioflag & _IO_FLAG_RD) {
        attr->rcount++;
    }

    sflag = ocb->sflag & SH_MASK;

    if (sflag == SH_DENYRW || sflag == SH_DENYRD) {
        attr->rlocks++;
    }

    if (sflag == SH_DENYRW || sflag == SH_DENYWR) {
        attr->wlocks++;
    }

    attr->count++;

    return EOK;
}
