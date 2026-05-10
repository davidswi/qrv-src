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

static void xfer_fault(tThread * thp, CPU_REGISTERS * regs, unsigned flags)
{
    xfer_longjmp(*xfer_env, -1, regs);
}

const struct fault_handlers xfer_fault_handlers = {
    xfer_fault, 0
};

int xferpulse(tThread * dthp, iov_t * dst, int parts, uint32_t code, uintptr_t value, int32_t scoid)
{
    struct _pulse *addr;
    size_t len;
    uintptr_t last;
    int status;
    jmp_buf env;

#ifndef NDEBUG
    /* Make sure iov's address space is accessable */
    if (dthp->aspace_prp && dthp->aspace_prp != aspaces_prp[get_cpunum()]) {
        crash();
    }
#endif

    xfer_env = &env;
    if ((status = xfer_setjmp(*xfer_env))) {
        return (status);
    }

    SET_XFER_HANDLER(&xfer_fault_handlers);

    /* Special case for 1 part messages */
    if (parts < 0) {
        addr = (struct _pulse *) dst;
        len = (size_t)(-parts);
    } else {
        addr = (struct _pulse *) GETIOVBASE(dst);
        len = GETIOVLEN(dst);
    }

    /* Make dest will hold a pulse */
    if (len < sizeof(*addr)) {
        SET_XFER_HANDLER(0);
        return (XFER_DST_FAULT);
    }

    /* Make sure address is within range for process */
    last = (uintptr_t) addr + len - 1;
    if ((uintptr_t) addr > last
        || !WITHIN_BOUNDARY((uintptr_t) addr, last, dthp->process->boundary_addr)) {
        SET_XFER_HANDLER(0);
        return (XFER_DST_FAULT);
    }

    /* Write pulse */
    addr->type = _PULSE_TYPE;
    addr->subtype = _PULSE_SUBTYPE;
    addr->code = (_Int8t)code;
    addr->value.sival_ptr = (void *) value;
    addr->scoid = scoid;

    SET_XFER_HANDLER(0);
    return (0);
}
