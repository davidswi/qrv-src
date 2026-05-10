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
#include <sys/mman.h>
#include <sys/qrv_core.h>

extern void __my_thread_exit(void *);

const pthread_attr_t pthread_attr_default = {
    PTHREAD_CREATE_JOINABLE |
        PTHREAD_SCOPE_SYSTEM |
        PTHREAD_CANCEL_DEFERRED | PTHREAD_CANCEL_ENABLE | PTHREAD_INHERIT_SCHED,
    0,                          /* No size so kernel will allocate PTHREAD_STACK_MIN    */
    0,                          /* No stackaddr so kernel will allocate one */
    __my_thread_exit,           /* Exit that is always register passing */
    -1,                         /* Ignored because of PTHREAD_INHERIT_SCHED */
    { -1, -1 },                 /* Ignored because of PTHREAD_INHERIT_SCHED */
    __PAGESIZE,                 /* Default guardpage size should default to PAGESIZE */
    0,                          /* Default stack preallocation */
};
