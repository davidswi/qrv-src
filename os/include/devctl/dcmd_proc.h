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


#ifndef __DCMD_PROC_H_INCLUDED
#define __DCMD_PROC_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef _DEVCTL_H_INCLUDED
#include <devctl.h>
#endif

__BEGIN_DECLS

typedef struct _dcmd_memmgr_memobj_old {
    off64_t offset;
    _Uint64t size;
    _Int32t flags;
} dcmd_memmgr_memobj_old;

typedef struct _dcmd_memmgr_memobj {
    off64_t offset;
    _Uint64t size;
    _Int32t flags;
    _Uint32t special;
    _Uint32t reserved[2];
} dcmd_memmgr_memobj;


#define __PROC_SUBCMD_PROCFS	0
#define __PROC_SUBCMD_MEMMGR	100
#define __PROC_SUBCMD_USER      200


/* This call is made to change attributes of a memory object
 associated with the file descriptor.
 Args: A dcmd_memmgr_memobj structure with the new attributes is
 provided as input.
 Notes: This function is for internal use and should not be called
 directly.  Instead use the shm_ctl() cover function.  */
#define DCMD_MEMMGR_MEMOBJ_OLD	__DIOT(_DCMD_PROC, __PROC_SUBCMD_MEMMGR + 0, dcmd_memmgr_memobj_old)
#define DCMD_MEMMGR_MEMOBJ	__DIOT(_DCMD_PROC, __PROC_SUBCMD_MEMMGR + 0, dcmd_memmgr_memobj)

__END_DECLS
#endif
