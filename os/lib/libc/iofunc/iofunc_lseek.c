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
#include <errno.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_lseek(resmgr_context_t *ctp, io_lseek_t *msg, iofunc_ocb_t *ocb,
                 iofunc_attr_t *attr)
{
    off64_t offset;

    offset = (off64_t) msg->i.offset;

    switch (msg->i.whence) {
    case SEEK_SET:
        break;

    case SEEK_CUR:
        offset += ocb->offset;
        break;

    case SEEK_END:
        offset += ocb->attr->nbytes;
        break;

    default:
        return EINVAL;
    }

    if (offset < 0) {
        return EINVAL;
    }

    if (IS32BIT(attr, ocb->ioflag) && offset > LONG_MAX)
        return EOVERFLOW;

    ocb->offset = offset;

    if (msg->i.combine_len & _IO_COMBINE_FLAG) {
        return EOK;
    }

    msg->o = (_Uint64t) offset;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
}
