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

#include <sys/mman.h>
#include <sys/trace.h>
#include "externs.h"

int memmgr_debug_info(resmgr_context_t * ctp, tProcess * prp, mem_debug_info_t * msg)
{
    int ret;

    ret = memmgr.debuginfo(prp, &msg->i);

#if defined(CONFIG_INSTRUMENTATION)
    if (ret == EOK) {
        iov_t iov[4];
        SETIOV(iov, &prp->pid, sizeof(prp->pid));
        SETIOV(iov + 1, &msg->i.vaddr, sizeof(msg->i.vaddr));
        SETIOV(iov + 2, &msg->i.size, sizeof(msg->i.size));
        SETIOV(iov + 3, msg->i.path, strlen(msg->i.path));
        (void) KerextAddTraceEventIOV(_TRACE_SYSTEM_C, QRV_TRACE_SYS_MAPNAME, iov, 4);
    }
#endif

    return ret;
}
