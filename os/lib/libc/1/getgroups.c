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
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/qrv_core.h>

int getgroups(int gidsetsize, gid_t grouplist[])
{
    struct _client_info info;

    ConnectClientInfo(-1, &info, NGROUPS_MAX);
    if (gidsetsize) {
        if (gidsetsize < info.cred.ngroups) {
            errno = EINVAL;
            return -1;
        }
        memcpy(grouplist, info.cred.grouplist,
               info.cred.ngroups * sizeof info.cred.grouplist[0]);
    }
    return (int) info.cred.ngroups;
}
