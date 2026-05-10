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

#undef _LARGEFILE64_SOURCE
#define _LARGEFILE64_SOURCE 1
#undef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS	64

#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int resmgr_devino(int id, dev_t *pdevno, ino64_t *pino)
{
    struct link *p;
    struct stat buff;

    if (!(p = _resmgr_link_query(id, 1)) || fstat(p->link_id, &buff) == -1) {
        if (p) {
            _resmgr_link_return(p, 1);
        }
        errno = EINVAL;
        return -1;
    }
    _resmgr_link_return(p, 1);
    *pdevno = buff.st_dev;
    *pino = buff.st_ino;
    return 0;
}
