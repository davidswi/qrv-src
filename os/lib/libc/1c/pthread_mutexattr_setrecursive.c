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

int pthread_mutexattr_setrecursive(pthread_mutexattr_t *attr, int recursive)
{
    attr->flags =
        (attr->
         flags & ~(unsigned) PTHREAD_RECURSIVE_MASK) | ((unsigned) recursive &
                                                        PTHREAD_RECURSIVE_MASK);
    return EOK;
}
