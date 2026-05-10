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

#include <errno.h>
#include <sys/memmsg.h>
#include <stddef.h>
#include <unistd.h>
#include <atomic.h>
#include <sys/resmgr.h>
#include <sys/qrv_core.h>
#include "resmgr.h"

int _resmgr_mmap_handler(resmgr_context_t *ctp, resmgr_iomsgs_t *msg)
{
    int n;
    struct binding *binding;

    if (ctp->info.pid != SYSMGR_PID) {
        return ENOSYS;
    }

    if ((binding = (struct binding *) _resmgr_handle(&msg->mmap.i.info, 0,
                                                     _RESMGR_HANDLE_FIND_LOCK)) ==
        (void *) -1) {
        return EBADF;
    }

    atomic_add(&binding->count, 1);
    _resmgr_handle(&msg->mmap.i.info, 0, _RESMGR_HANDLE_UNLOCK);

    _resmgr_handle(&ctp->info, 0, _RESMGR_HANDLE_FIND_LOCK);

    n = _resmgr_io_handler(ctp, msg, binding);

    _resmgr_close_handler(ctp, binding);

    return n;
}
