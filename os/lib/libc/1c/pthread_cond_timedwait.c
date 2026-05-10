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

#include <errno.h>
#include <pthread.h>
#include <inttypes.h>
#include <sys/qrv_core.h>
#include <inttypes.h>
#include "cpucfg.h"

int
pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                       const struct timespec *abstime)
{
    int ret;
    uint64_t t;

    if ((mutex->owner & ~QRV_SYNC_WAITING) != LIBC_TLS()->__owner) {
        return EPERM;
    }

    if (!TIMESPEC_VALID(abstime)) {
        return EINVAL;
    }

    t = timespec2nsec(abstime);

    // Passing a NULL for event is the same as notify = SIGEV_UNBLOCK
    if ((ret =
         TimerTimeout_r(cond->owner ==
                        QRV_SYNC_INITIALIZER ? CLOCK_REALTIME : (clockid_t) cond->count,
                        TIMER_ABSTIME | QRV_TIMEOUT_CONDVAR, 0, &t, 0)) != EOK) {
        return ret;
    }

    if ((ret = SyncCondvarWait_r((sync_t *) cond, (sync_t *) mutex)) == EINTR) {
        ret = EOK;
    }
    return ret;
}
