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
#include <fcntl.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int _resmgr_access(resmgr_context_t *ctp, struct _msg_info *msginfo, int ioflag,
                   unsigned key1, void *msg, int size)
{
    int status;
    struct _client_info info1, info2;

    // If the same process, it is fine
    if (ctp->info.scoid == msginfo->scoid) {
        return EOK;
    }

    if ((status = ConnectClientInfo_r(ctp->info.scoid, &info1, 0)) != EOK) {
        return status;
    }

    if ((status = ConnectClientInfo_r(msginfo->scoid, &info2, 0)) != EOK) {
        return status;
    }
    // allow root or same effective user id.
    if (ioflag & O_REALIDS) {
        if (info1.cred.ruid == 0 || info1.cred.ruid == info2.cred.ruid) {
            return EOK;
        }
    } else {
        if (info1.cred.euid == 0 || info1.cred.euid == info2.cred.euid) {
            return EOK;
        }
    }

    if (msg && key1) {
        unsigned key2;

        SETIOV(ctp->iov + 0, msg, size);

        // If key is valid, the process manager authorized this dup, so allow it
        if (MsgKeyData_r(ctp->rcvid, QRV_KEYDATA_VERIFY, key1, &key2, ctp->iov + 0, 1) ==
            EOK && key2 == 0) {
            return EOK;
        }
    }

    return EACCES;
}
