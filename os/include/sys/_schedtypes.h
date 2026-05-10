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

#ifndef _SYS_SCHEDTYPES_H
#define _SYS_SCHEDTYPES_H

typedef struct sched_param {
    int32_t sched_priority;
    int32_t sched_curpriority;
    union {
        /* Make sure it occupies at least 32 bytes */
        int32_t _reserved[8];
        struct {
            int32_t ss_low_priority;
            int32_t ss_max_repl;
            struct timespec ss_repl_period;
            struct timespec ss_init_budget;
        };
    };
} sched_param_t;

#endif
