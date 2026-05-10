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
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_attr_lock(iofunc_attr_t *attr)
{
    pthread_t tid = pthread_self();
    int status;

    if ((status = _sleepon_lock(&_iofunc_sleepon_default)) != EOK) {
        return status;
    }
    while (attr->lock_count && tid != attr->lock_tid) {
        if ((status = _sleepon_wait(&_iofunc_sleepon_default, &attr->lock_tid, 0)) != EOK
            && status != EINTR) {
            _sleepon_unlock(&_iofunc_sleepon_default);
            return status;
        }
    }
    attr->lock_tid = tid;
    attr->lock_count++;
    return _sleepon_unlock(&_iofunc_sleepon_default);
}
