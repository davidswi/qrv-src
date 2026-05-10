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
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <minmax.h>
#include <sys/iofunc.h>
#include <sys/netmgr.h>
#include "iofunc.h"

int iofunc_fdinfo_default(resmgr_context_t *ctp, io_fdinfo_t *msg, iofunc_ocb_t *ocb)
{
    int pathmax;
    int len;
    unsigned flags = msg->i.flags;

    if ((pathmax =
         (int) ((ctp->msg_max_size - (unsigned) ctp->offset) - sizeof msg->o)) < 0) {
        return EMSGSIZE;
    }
    pathmax = min(pathmax, msg->i.path_len);
    memset(msg->o.zero, 0x00, sizeof msg->o.zero);

    (void) iofunc_fdinfo(ctp, ocb, ocb->attr, &msg->o.info);

    // Check if the request comes from a remote machine.
    if (ND_NODE_CMP(ctp->info.srcnd, ND_LOCAL_NODE)) {
        flags &= ~(unsigned) _FDINFO_FLAG_LOCALPATH;
    }

    if ((len = resmgr_pathname(ctp->id, flags, (char *) (&msg->o + 1), pathmax)) == -1) {
        len = 0;
    }

    _IO_SET_FDINFO_LEN(ctp, len);
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + (unsigned) min_int(pathmax, len));
}
