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
#include <cpu_inline.h>
#define mem_barrier() __cpu_membarrier()
#include "cpucfg.h"

int
 (pthread_mutex_unlock) (pthread_mutex_t * mutex) {
    if ((mutex->owner & ~QRV_SYNC_WAITING) == LIBC_TLS()->__owner) {
        if (--mutex->count <= 0 || (mutex->count & QRV_SYNC_COUNTMASK) == 0) {
            mem_barrier();
            if (__mutex_smp_xchg(&mutex->owner, 0) & QRV_SYNC_WAITING
                || mutex->count & QRV_SYNC_PRIOCEILING) {
                return SyncMutexUnlock_r((sync_t *) mutex);
            }
        }
        return EOK;
    }
    return EPERM;
}
