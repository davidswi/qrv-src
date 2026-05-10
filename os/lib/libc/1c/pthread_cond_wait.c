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

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    int ret;

    if ((mutex->owner & ~QRV_SYNC_WAITING) != LIBC_TLS()->__owner) {
        return EPERM;
    }
    ret = SyncCondvarWait_r((sync_t *) cond, (sync_t *) mutex);
    /* _r variant returns -errno on error, 0 on success */
    if (ret == -EINTR || ret == EOK)
        return EOK;
    return ret < 0 ? -ret : ret;
}
