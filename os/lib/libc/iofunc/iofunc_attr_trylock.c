/*
 * iofunc_attr_trylock() — try to lock an iofunc attribute (non-blocking).
 *
 * Original copyright:
 *     (c) 2007 QNX Software Systems. All Rights Reserved.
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

int iofunc_attr_trylock(iofunc_attr_t *attr)
{
    pthread_t tid = pthread_self();
    int status;

    if ((status = _sleepon_lock(&_iofunc_sleepon_default)) != EOK)
        return status;
    if (attr->lock_count && tid != attr->lock_tid) {
        _sleepon_unlock(&_iofunc_sleepon_default);
        return EBUSY;
    }
    attr->lock_tid = tid;
    attr->lock_count++;
    return _sleepon_unlock(&_iofunc_sleepon_default);
}
