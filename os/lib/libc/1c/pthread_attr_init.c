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
#include <unistd.h>
#include <sys/qrv_core.h>

int pthread_attr_init(pthread_attr_t *attr)
{
    static long pagesize;
    int ret;

    *attr = pthread_attr_default;
    if ((ret = SchedGet_r(0, 0, (struct sched_param *) &attr->sched_param)) < 0) {
        return -ret;
    }
    attr->policy = ret;

    if (pagesize == 0) {
        ret = errno;
        if ((pagesize = sysconf(_SC_PAGESIZE)) == -1) {
            errno = ret;
        }
    }

    attr->guardsize = pagesize <= 0 ? 0 : (unsigned) pagesize;

    return EOK;
}
