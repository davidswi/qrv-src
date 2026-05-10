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

int iofunc_attr_unlock(iofunc_attr_t *attr)
{
    if (attr->lock_tid == pthread_self() && attr->lock_count != 0) {
        int status;

        if ((status = _sleepon_lock(&_iofunc_sleepon_default)) != EOK) {
            return status;
        }

        if (--attr->lock_count == 0) {
            if ((status =
                 _sleepon_signal(&_iofunc_sleepon_default, &attr->lock_tid)) != EOK) {
                _sleepon_unlock(&_iofunc_sleepon_default);
                return status;
            }
        }
        return _sleepon_unlock(&_iofunc_sleepon_default);
    }
    return EPERM;
}
