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

/**
 * \brief Create a new thread
 */
int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                   void *(*start_routine)(void *), void *arg)
{
    int tid;

    while ((tid =
            ThreadCreate_r(0, start_routine, arg,
                           attr ? attr : &pthread_attr_default)) < 0) {
        if (tid != -EINTR) {
            return -tid;
        }
    }
    if (thread) {
        *thread = (pthread_t) tid;
    }
    return EOK;
}
