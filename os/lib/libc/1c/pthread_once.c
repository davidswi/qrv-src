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

static void pthread_once_cancel(void *data)
{
    pthread_mutex_t *mutex = data;

    pthread_mutex_unlock(mutex);
}

int __pthread_once(pthread_once_t *once_control, void (*init_routine)(void))
{
    int ret;

    if ((ret = pthread_mutex_lock(&once_control->mutex)) != EOK) {
        return (once_control->once != 0) ? EOK : ret;
    }

    if (once_control->once == 0) {
        pthread_cleanup_push(pthread_once_cancel, &once_control->mutex);
        init_routine();
        pthread_cleanup_pop(0);
        once_control->once = 1;
    }

    if (pthread_mutex_unlock(&once_control->mutex) == EOK) {
        pthread_mutex_destroy(&once_control->mutex);
    }
    return EOK;
}

#undef pthread_once
int pthread_once(pthread_once_t *once_control, void (*init_routine)(void))
{
    if (once_control->once == 0) {
        return __pthread_once(once_control, init_routine);
    }
    return EOK;
}
