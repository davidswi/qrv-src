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

#ifndef PROCMGR_INTERNAL_H
#define PROCMGR_INTERNAL_H

#define PROC_CODE_TERM			(SI_MINAVAIL + 1)
#define PROC_CODE_STOP			(SI_MINAVAIL + 2)
#define PROC_CODE_CONT			(SI_MINAVAIL + 3)
#define PROC_CODE_CHILD_EXITED		(SI_MINAVAIL + 4)

struct wait_entry {
    struct wait_entry *next;
    int rcvid;
    id_t id;
    short idtype;
    short options;
};

struct vfork_info {
    int rcvid;
    struct _thread_local_storage tls;
    void *frame_base;
    unsigned frame_size;
    unsigned frame[1];
};

extern tSoul wait_souls;

#include <procmgr_proto.h>

extern void procmgr_context_init(void);

#endif
