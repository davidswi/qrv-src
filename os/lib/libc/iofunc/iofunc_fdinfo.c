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

#define _FILE_OFFSET_BITS		64
#define _IOFUNC_OFFSET_BITS		64
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_fdinfo(resmgr_context_t *ctp, iofunc_ocb_t *ocb, iofunc_attr_t *attr,
                  struct _fdinfo *info)
{
    if (!attr) {
        attr = ocb->attr;
    }
    info->mode = attr->mode;
    info->ioflag = (_Uint32t) ocb->ioflag;
    info->offset = (_Uint64t) ocb->offset;
    info->size = (_Uint64t) attr->nbytes;
    info->sflag = ocb->sflag;
    info->count = attr->count;
    info->rcount = attr->rcount;
    info->wcount = attr->wcount;
    info->rlocks = attr->rlocks;
    info->wlocks = attr->wlocks;
    memset(&info->zero, 0x00, sizeof info->zero);
    info->flags = 0;
    if (PTR_VALUE(attr->lock_list, iofunc_lock_list_t)) {
        info->flags |= _FDINFO_LOCKS;
    }
    if (attr->mmap_list) {
        info->flags |= _FDINFO_MMAPS;
    }
    return EOK;
}
