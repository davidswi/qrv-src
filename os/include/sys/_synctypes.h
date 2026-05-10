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

#ifndef _SYS_SYNCTYPES_H
#define _SYS_SYNCTYPES_H

/*
 * owner
 *  -1       Static initalized mutex which is auto created on SyncWait
 *  -2       Destroyed mutex
 *  -3       Named semaphore (the count is used as an fd)
 */
typedef struct _sync {
    long          count;        /* Count for recursive mutexes and semaphores */
    unsigned long owner;        /* Thread id (valid for mutex only) */
} sync_t;

typedef struct _sync_attr {
    int protocol;
    unsigned int flags;
    int prioceiling;            /* Not implemented yet */
    int clockid;                /* Condvars only */
    int reserved[4];
} sync_attr_t;

#endif
