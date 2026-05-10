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

/*************************************************************************
 *************************************************************************
 **
 ** This file may be overridden in a CPU specific directory with code
 ** optimized for the particular machine.
 **
 *************************************************************************
 *************************************************************************/

#include <unistd.h>
#include <setjmp.h>
#include "externs.h"

/* use xfer_fault_handlers_xferlen, in case that xfer_fault is for no setjmp version */
static void xfer_fault(tThread * thp, CPU_REGISTERS * regs, unsigned flags)
{
    xfer_longjmp(*xfer_env, -1, regs);
}

static const struct fault_handlers xfer_fault_handlers_xferlen = {
    xfer_fault, 0
};

int xferlen(tThread * thp, iov_t * iov, int parts)
{
    size_t len;
    int status;
    jmp_buf env;

    if (parts < 0) {
        return -parts;
    }
#ifndef NDEBUG
    /* Make sure iov's address space is accessable */
    if (thp->aspace_prp && thp->aspace_prp != aspaces_prp[get_cpunum()]) {
        crash();
    }
#endif

    xfer_env = &env;
    if ((status = xfer_setjmp(*xfer_env))) {
        return (status);
    }

    SET_XFER_HANDLER(&xfer_fault_handlers_xferlen);

    len = 0;
    while (parts > 0) {
        len += GETIOVLEN(iov);
        ++iov;
        --parts;
    }

    SET_XFER_HANDLER(0);

    return (int)len;
}
