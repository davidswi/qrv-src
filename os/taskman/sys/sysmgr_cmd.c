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

#include "externs.h"

int sysmgr_cmd(resmgr_context_t * ctp, sys_cmd_t * msg)
{
    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP16(&msg->i.cmd);
        ENDIAN_SWAP32(&msg->i.mode);
    }
    switch (msg->i.cmd) {
    case _SYS_CMD_REBOOT:
        if (!proc_isaccess(0, &ctp->info)) {
            return EPERM;
        }
        RebootSystem(0);
        break;
    case _SYS_CMD_SHUTDOWN:
        if (!proc_isaccess(0, &ctp->info)) {
            return EPERM;
        }
        ShutdownSystem();
        break;
    case _SYS_CMD_CPUMODE:
        if (!proc_isaccess(0, &ctp->info)) {
            return EPERM;
        }
        return SysCpumode((int)msg->i.mode);
    default:
        break;
    }
    return ENOSYS;
}
