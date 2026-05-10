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

#include <inttypes.h>
#include <time.h>
#include <sys/qrv_core.h>

int timer_timeout(clockid_t id, int flags, const struct sigevent *notify,
                  const struct timespec *ntime, struct timespec *otime)
{
    int ret;
    uint64_t o, n;

    if (ntime) {
        n = timespec2nsec(ntime);
    }

    ret = TimerTimeout(id, flags, notify, ntime ? &n : 0, otime ? &o : 0);

    if (otime) {
        nsec2timespec(otime, o);
    }

    return ret;
}
