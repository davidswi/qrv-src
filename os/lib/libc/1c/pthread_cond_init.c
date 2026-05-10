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

#include <pthread.h>
#include <errno.h>
#include <sys/qrv_core.h>

int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
    return SyncTypeCreate_r(QRV_SYNC_COND, (sync_t *) cond, attr);
}
