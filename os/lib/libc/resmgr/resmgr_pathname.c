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
#include <sys/stat.h>
#include <sys/iomgr.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int resmgr_pathname(int id, unsigned flags, char *path, int maxbuf)
{
    struct link *p;
    int len;

    if (!(p = _resmgr_link_query(id, 1))
        || (len = iofdinfo(p->link_id, flags, 0, path, maxbuf)) == -1) {
        errno = EINVAL;
        len = -1;
    }
    if (p) {
        _resmgr_link_return(p, 1);
    }
    return len;
}
