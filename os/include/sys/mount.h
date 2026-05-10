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
 *  sys/mount.h
 */

#ifndef __MOUNT_H_INCLUDED
#define __MOUNT_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __STATVFS_H_INCLUDED
 #include <sys/statvfs.h>
#endif

/* These flags match with the iofunc mount flags and can be masked directly */
#define _MOUNT_READONLY	ST_RDONLY	/* read only */
#define _MOUNT_NOEXEC	ST_NOEXEC	/* can't exec from filesystem */
#define _MOUNT_NOSUID	ST_NOSUID	/* don't honor setuid bits on fs */
#define _MOUNT_NOCREAT	ST_NOCREAT	/* don't allow creat on this fs */
#define _MOUNT_OFF32	ST_OFF32	/* Limit off_t to 32 bits */
#define _MOUNT_NOATIME	ST_NOATIME	/* don't update times if only atime is dirty */

/* These flags match with the RESMGR flags if you shift by 32 bits */
#define _MOUNT_BEFORE   0x00010000U /* call pathname attach with RESMGR_FLAG_BEFORE */
#define _MOUNT_AFTER    0x00020000U /* call pathname attach with RESMGR_FLAG_AFTER */
#define _MOUNT_OPAQUE   0x00040000U /* call pathname attach with RESMGR_FLAG_OPAQUE */

/* These flags are mount specific */
#define _MOUNT_UNMOUNT  0x00001000U /* Unmount this path */
#define _MOUNT_REMOUNT  0x00002000U /* This path is already mounted, perform an update */
#define _MOUNT_FORCE    0x00004000U /* Force an unmount or a remount change */
#define _MOUNT_ENUMERATE 0x00008000U /* Auto-detect on this device */
#define _MOUNT_IMPLIED  0x00080000U /* The mountpoint is unspecified by client */

#define _MFLAG_OCB      0x80000000U /* Attempt to open the device and send and ocb to server */
#define _MFLAG_SPEC     0x40000000U /* Send the special device string to the server */
#define _MFLAG_STRUCT   0x20000000U /* The data is not a string, but a structure and datalen is defined */

__BEGIN_DECLS

/*
 If spec starts with a leading / then the device will be
 opened and an ocb send along with the mount request.

 If datalen is < 0 then it is assumed that data contains
 a null terminated string.
*/
int mount(const char *spec, const char *dir, int flags,
          const char *type, const void *data, int datalen);

/*
 There are currently no flags defined for umount
*/
int umount(const char *dir, int flags);

__END_DECLS

/*
 This is a helper routine for argument parsing
*/
#define _MOPTION_RDONLY		"ro"
#define _MOPTION_RDWR		"rw"
#define _MOPTION_EXEC		"exec"
#define _MOPTION_NOEXEC		"noexec"
#define _MOPTION_SUID		"suid"
#define _MOPTION_NOSUID		"nosuid"
#define _MOPTION_ATIME		"atime"
#define _MOPTION_NOATIME	"noatime"
#define _MOPTION_REMOUNT	"remount"
#define _MOPTION_ENUMERATE	"enumerate"
#define _MOPTION_BEFORE		"before"
#define _MOPTION_AFTER		"after"
#define _MOPTION_OPAQUE		"opaque"
#define _MOPTION_NOSTAT		"nostat"
char * mount_parse_generic_args(char *options, unsigned *flags);

/*
 * Commonly used system mount strings
 */

#define UNIX_FS_TYPE			"unix"
#define NFS_FS_TYPE			"nfs"
#define CIFS_FS_TYPE			"cifs"
#define QNX4_FS_TYPE			"qnx4"
#define EXT2_FS_TYPE			"ext2"
#define DOS_FS_TYPE			"dos"
#define CD_FS_TYPE			"cd"
#define FLASH_FS_TYPE			"flash"

#endif
