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

int iofunc_pathconf(resmgr_context_t *ctp, io_pathconf_t *msg, iofunc_ocb_t *ocb,
                    iofunc_attr_t *attr)
{
    iofunc_mount_t *mountp = attr->mount;
    int value = 0;
    unsigned conf;

    if (mountp) {
        conf = mountp->conf;
    } else {
        conf = IOFUNC_PC_CHOWN_RESTRICTED | IOFUNC_PC_NO_TRUNC;
    }

    switch (msg->i.name) {
    case _PC_CHOWN_RESTRICTED:
        value = (conf & IOFUNC_PC_CHOWN_RESTRICTED) ? 1 : 0;
        break;

    case _PC_NO_TRUNC:
        value = (conf & IOFUNC_PC_NO_TRUNC) ? 1 : 0;
        break;

    case _PC_SYNC_IO:
        value = (conf & IOFUNC_PC_SYNC_IO) ? 1 : 0;
        break;

    case _PC_LINK_DIR:
        value = (conf & IOFUNC_PC_LINK_DIR) ? 1 : 0;
        break;

    case _PC_SYMLOOP_MAX:
        value = SYMLOOP_MAX;
        break;

    case _PC_ASYNC_IO:
        value = _POSIX_ASYNC_IO;
        break;

    case _PC_PRIO_IO:
        value = _POSIX_PRIO_IO;
        break;

    default:
        return _RESMGR_DEFAULT;
    }

    _IO_SET_PATHCONF_VALUE(ctp, value);
    return EOK;
}
