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



/*
 *  sys/pathmsg.h
 */

#ifndef __PATHMSG_H_INCLUDED
#define __PATHMSG_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __SYSMSG_H_INCLUDED
#include <sys/sysmsg.h>
#endif

#ifndef __IOMSG_H_INCLUDED
#include <sys/iomsg.h>
#endif

#define PATHMGR_PID		SYSMGR_PID
#define PATHMGR_CHID		SYSMGR_CHID
#define PATHMGR_COID		SYSMGR_COID
#define PATHMGR_HANDLE		SYSMGR_HANDLE
#define PATHMGR_HANDLE_REMOTE	(SYSMGR_HANDLE+1)

enum {
    _PATH_RESOLVE = _PATHMGR_BASE,
    _PATH_CHDIR,
    _PATH_CHROOT
};

#endif
