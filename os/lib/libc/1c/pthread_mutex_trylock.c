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
#include <sys/qrv_core.h>
#include "cpucfg.h"

int
 (pthread_mutex_trylock) (pthread_mutex_t * mutex) {
    unsigned long owner, id = LIBC_TLS()->__owner;
    int ret;

    // Is it unlocked?
    if ((owner = __mutex_smp_cmpxchg(&mutex->owner, 0, id)) == 0) {
        ++mutex->count;
        return EOK;
    }
    // Is it recursive and locked by me?
    if ((mutex->count & QRV_SYNC_NONRECURSIVE) == 0) {
        if ((owner & ~QRV_SYNC_WAITING) == id) {
            ++mutex->count;
            return EOK;
        }
    }
    // Static intialized. Do an immediate tineout so no threads block.
    if (owner == QRV_SYNC_INITIALIZER) {
        (void) TimerTimeout_r(CLOCK_REALTIME, QRV_TIMEOUT_MUTEX, NULL, NULL, NULL);
        if ((ret = SyncMutexLock_r((sync_t *) mutex)) != EOK) {
            return (ret == ETIMEDOUT) ? EBUSY : ret;
        }

        ++mutex->count;
        return EOK;
    }

    if (mutex->owner == QRV_SYNC_DESTROYED) {
        return EINVAL;
    }

    return EBUSY;
}
