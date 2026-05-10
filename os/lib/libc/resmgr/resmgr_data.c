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
#include <sys/resmgr.h>
#include "resmgr.h"

struct link *_resmgr_link_list;
struct _resmgr_handle_table _resmgr_io_table = {
    NULL,                       /* vector */
    NULL,                       /* free_list */
    PTHREAD_MUTEX_INITIALIZER,  /* mutex */
    PTHREAD_COND_INITIALIZER,   /* cond */
    0,                          /* nentries */
    0,                          /* total */
    0,                          /* free */
    _RESMGR_CLIENT_MIN * _RESMGR_CLIENT_FD_MIN, /* min */
    NULL,                       /* free_buckets */
    0,                          /* total_buckets */
    0,                          /* nfree_buckets */
    _RESMGR_CLIENT_MIN,         /* min_buckets */
    _RESMGR_CLIENT_FD_MAX / 4   /* nlists_max (size of each bucket) */
};

struct pulse_func *_resmgr_pulse_list;

pthread_key_t _resmgr_thread_key;
