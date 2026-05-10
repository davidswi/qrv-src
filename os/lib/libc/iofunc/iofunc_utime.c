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
#include <errno.h>
#include <sys/iofunc.h>

int iofunc_utime(resmgr_context_t *ctp, io_utime_t *msg, iofunc_ocb_t *ocb,
                 iofunc_attr_t *attr)
{
    int status;
    struct _client_info info;

    // Get the client credentials
    if ((status = iofunc_client_info(ctp, ocb->ioflag, &info)) != EOK) {
        return status;
    }
    // Check for owner or appropriate privileges (if current also allow writers)
    if ((status =
         iofunc_check_access(ctp, attr, msg->i.cur_flag ? S_ISUID | S_IWRITE : S_ISUID,
                             &info)) != EOK) {
        return status;
    }
    // Is it a read only filesystem?
    if (attr->mount && (attr->mount->flags & _MOUNT_READONLY)) {
        if (!(attr->flags & IOFUNC_ATTR_SYNTHETIC))
            return EROFS;
    }

    if (msg->i.cur_flag) {
        attr->flags |= (IOFUNC_ATTR_ATIME | IOFUNC_ATTR_MTIME);
    } else {
        attr->atime = msg->i.times.actime;
        attr->mtime = msg->i.times.modtime;
        attr->flags &= ~(uint32_t) (IOFUNC_ATTR_ATIME | IOFUNC_ATTR_MTIME);
    }

    // Mark ctime for update
    attr->flags |= (IOFUNC_ATTR_CTIME | IOFUNC_ATTR_DIRTY_TIME);

    return iofunc_time_update(attr);
}
