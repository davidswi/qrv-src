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

#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <share.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_openfd(resmgr_context_t *ctp, io_openfd_t *msg, iofunc_ocb_t *ocb,
                  iofunc_attr_t *attr)
{
    io_open_t io_open;
    int status;

    memset(&io_open, 0x00, sizeof io_open);
    io_open.connect.ioflag = msg->i.ioflag & (_IO_FLAG_MASK | O_SETFLAG | O_TRUNC);
    io_open.connect.sflag = msg->i.sflag;
    io_open.connect.access = ocb->ioflag & _IO_FLAG_MASK;

    /* We want to compare the operational permissions (R,W,RW) and not open attributes */
    if ((io_open.connect.ioflag & io_open.connect.access) !=
        (io_open.connect.ioflag & _IO_FLAG_MASK)) {
        return EACCES;
    }

    if ((status = _iofunc_open(ctp, &io_open, attr, 0, 0)) != EOK) {
        return status;
    }
    msg->i.ioflag = io_open.connect.ioflag;

    return iofunc_ocb_attach(ctp, &io_open, 0, attr, _resmgr_iofuncs(ctp, &msg->i.info));
}
