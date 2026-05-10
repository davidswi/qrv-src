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

#ifndef _SYS_PTHREADTYPES_H
#define _SYS_PTHREADTYPES_H

#include <sys/_synctypes.h>
#include <sys/_schedtypes.h>

typedef int32_t pthread_t;
typedef int32_t pthread_key_t;

typedef sync_t          pthread_mutex_t;
typedef sync_attr_t     pthread_mutexattr_t;
typedef sync_t          pthread_cond_t;
typedef sync_attr_t     pthread_condattr_t;

/*
 * Structure for pthread_once()
 */
typedef struct _pthread_once {
    int         once;
    sync_t      mutex;
} pthread_once_t;

/*
 * Thread creation attributes.
 */
typedef struct _thread_attr {
    int         flags;
    size_t      stacksize;
    void        *stackaddr;
    void        (*exitfunc)(void *status);
    int         policy;
    sched_param_t sched_param;
    unsigned    guardsize;
    unsigned    prealloc;
    int         spare[2];
} pthread_attr_t;

#endif
