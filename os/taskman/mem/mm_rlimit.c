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

#include "pageman.h"


int rdecl rlimit_blown(tProcess * prp, int which, size_t new)
{
    //RUSH3: There probably should be an rlimit_t type for when we
    //RUSH3: support 64bit machines.
    ulong_t rlimit = prp->rlimit_vals_soft[which];

    if (rlimit == RLIM_INFINITY)
        return 0;
    if (new < rlimit)
        return 0;
    return 1;
}
