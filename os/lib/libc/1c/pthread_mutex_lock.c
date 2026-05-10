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

// This function must not be a cancellation point
// This function must not return EINTR

int
 (pthread_mutex_lock) (pthread_mutex_t * mutex) {
    unsigned long id = LIBC_TLS()->__owner;
    int ret;

    // Is it priority ceiling?
    if (!(mutex->count & QRV_SYNC_PRIOCEILING)) {
        // Is it unlocked?
        if (__mutex_smp_cmpxchg(&mutex->owner, 0, id) == 0) {
            ++mutex->count;
            return EOK;
        }
    }
    // Is it locked by me?
    if ((mutex->owner & ~QRV_SYNC_WAITING) == id) {
        if ((mutex->count & QRV_SYNC_NONRECURSIVE) == 0) {
            // We have it so bump the count.
            if ((mutex->count & QRV_SYNC_COUNTMASK) == QRV_SYNC_COUNTMASK) {
                return EAGAIN;  /* As per Unix 98 */
            }
            ++mutex->count;
            return EOK;
        }
        if ((mutex->count & QRV_SYNC_NOERRORCHECK) == 0) {
            return EDEADLK;
        }
    }
    // Someone else owns it. Wait for it. Or, ceiling case, enter kernel.
    if ((ret = SyncMutexLock_r((sync_t *) mutex)) != EOK) {
        return ret;
    }
    // We have it so bump the count.
    ++mutex->count;
    return EOK;
}
