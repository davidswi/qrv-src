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

_resmgr_func_t _resmgr_io_func(const resmgr_io_funcs_t *funcs, unsigned type)
{
    if (funcs) {
        if (type >= _IO_READ) {
            type -= _IO_READ;
            if (type < funcs->nfuncs) {
                return *(((_resmgr_func_t *) (&funcs->read)) + type);
            }
        }
    }
    return 0;
}
