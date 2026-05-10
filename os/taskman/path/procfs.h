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

#ifndef PROCFS_H
#define PROCFS_H

#include "externs.h"

#define PROCFS_FLAG_AS			0x0001U
#define PROCFS_FLAG_SELF		0x0002U
#define PROCFS_FLAG_LINK		0x0004U  /* Procmgr symlink information */
#define PROCFS_FLAG_MOUNT		0x0008U  /* Procmgr mount information */
#define PROCFS_FLAG_DIR			0x0010U  /* This entry a dir (for mount) */
#define PROCFS_FLAG_PROC		0x0020U  /* This is the "/proc" entry */
#define PROCFS_FLAG_MASK		0x00fcU  /* mask to see if it references a process */


struct procfs_ocb {
    struct procfs_ocb *next;
    pid_t pid;
    int ioflag;
    unsigned flags;
    int tid;
    uintptr_t offset;
    int rcvid;
    struct sigevent event;
    char tail[1];
};

struct procfs_waiting {
    struct procfs_waiting *next;
    int rcvid;
};

#endif

/* end of procfs.h */
