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
#include <devctl/dcmd_all.h>

int iofunc_devctl(resmgr_context_t *ctp, io_devctl_t *msg, iofunc_ocb_t *ocb,
                  iofunc_attr_t *attr)
{
    union {
        int oflag;
        int mountflag;
    } *data = (void *) (msg + 1);
    unsigned nbytes = 0;

    switch ((unsigned) msg->i.dcmd) {
    case (unsigned) DCMD_ALL_GETFLAGS:
        data->oflag = (ocb->ioflag & O_SETFLAG) | ((ocb->ioflag - 1) & O_ACCMODE);
        nbytes = sizeof data->oflag;
        break;

    case (unsigned) DCMD_ALL_SETFLAGS:
        if (data->oflag & (O_SYNC | O_DSYNC | O_RSYNC)) {
            iofunc_mount_t *mountp = attr->mount;

            if (!mountp || (mountp->conf & IOFUNC_PC_SYNC_IO) == 0) {
                return EINVAL;
            }
        }
        ocb->ioflag = (ocb->ioflag & ~O_SETFLAG) | (data->oflag & O_SETFLAG);
        break;

    case (unsigned) DCMD_ALL_GETMOUNTFLAGS:{
            iofunc_mount_t *mountp = attr->mount;

            data->mountflag = mountp ? (mountp->flags & IOFUNC_MOUNT_FLAGS) : 0;
            nbytes = sizeof data->mountflag;
            break;
        }

    case (unsigned) DCMD_ALL_FADVISE:
        if (S_ISFIFO(attr->mode)) {
            return ESPIPE;
        }
        return _RESMGR_DEFAULT;

    default:
        return _RESMGR_DEFAULT;
    }

    if (nbytes) {
        msg->o.ret_val = 0;
        return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + nbytes);
    }
    return EOK;
}
