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

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_sync_verify(resmgr_context_t *ctp, io_sync_t *msg, iofunc_ocb_t *ocb)
{
    iofunc_attr_t *attr = ocb->attr;
    iofunc_mount_t *mountp;

    if ((msg->i.flag & ~(uint32_t) (O_SYNC | O_DSYNC)) || !(mountp = attr->mount)
        || (mountp->conf & IOFUNC_PC_SYNC_IO) == 0) {
        return EINVAL;
    }
    return EOK;
}
