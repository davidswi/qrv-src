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

#include <sys/resmgr.h>
#include "resmgr.h"

int _resmgr_disconnect_handler(resmgr_context_t *ctp, resmgr_iomsgs_t *msg, int scoid)
{
    struct binding *binding;

    ctp->info.scoid = scoid;
    while ((binding =
            (struct binding *) _resmgr_handle(&ctp->info, 0,
                                              _RESMGR_HANDLE_DISCONNECT_LOCK)) !=
           (void *) -1) {
        ctp->info.msglen = sizeof msg->close;
        msg->close.i.type = _IO_CLOSE;
        msg->close.i.combine_len = sizeof msg->close.i;
        (void) _resmgr_io_handler(ctp, msg, binding);
    }
    ConnectDetach(scoid);
    return _RESMGR_NOREPLY;
}
