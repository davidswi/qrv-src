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

#include <time.h>
#include <errno.h>
#include <sys/qrv_core.h>

int nanosleep(const struct timespec *rqtp, struct timespec *rmtp)
{
    uint64_t t, otime;
    int r;

    if (rqtp == NULL || rqtp->tv_nsec < 0 || rqtp->tv_nsec >= 1000000000L) {
        errno = EINVAL;
        return -1;
    }
    t = (uint64_t)rqtp->tv_sec * 1000000000ULL + (uint64_t)rqtp->tv_nsec;
    r = TimerTimeout_r(CLOCK_REALTIME, QRV_TIMEOUT_NANOSLEEP, NULL, &t,
                       rmtp != NULL ? &otime : NULL);
    if (r != EOK) {
        if (rmtp != NULL) {
            rmtp->tv_sec  = (time_t)(otime / 1000000000ULL);
            rmtp->tv_nsec = (long)  (otime % 1000000000ULL);
        }
        errno = r;
        return -1;
    }
    return 0;
}
