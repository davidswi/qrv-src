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
#include <string.h>             /* for memset */
#include <pthread.h>

/*
 * Remember this functions is used by pthread_rwlockattr_init()
 * and barrier_attr_init() in the initial release of neutrino.
 */

int pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    memset(attr, 0, sizeof *attr);
    attr->flags = QRV_ATTR_MUTEX;
    attr->protocol = PTHREAD_PRIO_INHERIT;
    return EOK;
}
