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
 *  sys/pathmgr.h
 *

 */
#ifndef __PATHMGR_H_INCLUDED
#define __PATHMGR_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __FTYPE_H_INCLUDED
#include <sys/ftype.h>
#endif

#ifndef _UNISTD_H_INCLUDED
#include <unistd.h>
#endif

#ifndef _FCNTL_H_INCLUDED
#include <fcntl.h>
#endif

#define PATHMGR_FLAG_BEFORE	0x0001	/* Force path to be resolved before others at the same mountpoint */
#define PATHMGR_FLAG_AFTER	0x0002	/* Force path to be resolved after others at the same mountpoint */
#define PATHMGR_FLAG_OPAQUE	0x0004	/* Don't resolve to mountpoints with shorter pathname matches */
#define PATHMGR_FLAG_FTYPEONLY	0x0008	/* Matching ftype is required on the path */
#define PATHMGR_FLAG_FTYPEALL	0x0010	/* Matching all ftypes (for redirecting servers) */
#define PATHMGR_FLAG_STICKY	0x0020	/* No ID is associated with pathname, must procmgr_unlink() to remove */
#define PATHMGR_FLAG_DIR	0x0100	/* Allow resolving of longer pathnames */
#define PATHMGR_FLAG_SELF	0x0200	/* Allow resolving names to itself */

__BEGIN_DECLS

extern int pathmgr_link(const char *__path, _Uint32t __nd, pid_t __pid, int __chid, unsigned __handle, enum _file_type __file_type, unsigned __flags);
extern int pathmgr_symlink(const char *__path, const char *__symlink);
extern int pathmgr_unlink(const char *__path);

/*
 * Hook for taskman to override pathmgr_link with its own implementation
 * that manipulates the pathname tables directly (no IPC).
 */
extern int (*_pathmgr_link_hook)(const char *__path, _Uint32t __nd,
    pid_t __pid, int __chid, unsigned __handle,
    enum _file_type __file_type, unsigned __flags);

__END_DECLS

#endif
