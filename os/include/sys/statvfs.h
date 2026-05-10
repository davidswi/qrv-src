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
 *  sys/statvfs.h - VFS Filesystem information structure.
 *

 */

#ifndef __STATVFS_H_INCLUDED
#define __STATVFS_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef _SYS_FILETYPES_H
#include <sys/_filetypes.h>
#endif

struct statvfs {
    unsigned long f_bsize;      /* file system block size */
    unsigned long f_frsize;     /* fundamental filesystem block size */
#if _FILE_OFFSET_BITS - 0 == 64
    fsblkcnt_t f_blocks;        /* total number of blocks on file system in units of f_frsize */
    fsblkcnt_t f_bfree;         /* total number of free blocks */
    fsblkcnt_t f_bavail;        /* number of free blocks available to non-privileged process */
    fsfilcnt_t f_files;         /* total number of file serial numbers */
    fsfilcnt_t f_ffree;         /* total number of free file serial numbers */
    fsfilcnt_t f_favail;        /* number of file serial numbers available to non-privileged process */
#elif !defined(_FILE_OFFSET_BITS) || _FILE_OFFSET_BITS == 32
    fsblkcnt_t f_blocks;        /* total number of blocks on file system in units of f_frsize */
    fsblkcnt_t f_blocks_hi;
    fsblkcnt_t f_bfree;         /* total number of free blocks */
    fsblkcnt_t f_bfree_hi;
    fsblkcnt_t f_bavail;        /* number of free blocks available to non-privileged process */
    fsblkcnt_t f_bavail_hi;
    fsfilcnt_t f_files;         /* total number of file serial numbers */
    fsfilcnt_t f_files_hi;
    fsfilcnt_t f_ffree;         /* total number of free file serial numbers */
    fsfilcnt_t f_ffree_hi;
    fsfilcnt_t f_favail;        /* number of file serial numbers available to non-privileged process */
    fsfilcnt_t f_favail_hi;
#else
#error _FILE_OFFSET_BITS value is unsupported
#endif
    unsigned long f_fsid;       /* file system id */
    char f_basetype[16];        /* null terminated name of target file system */
    unsigned long f_flag;       /* bit mask of f_flag values */
    unsigned long f_namemax;    /* maximum filename length */
    unsigned long f_filler[21]; /* padding */
};

#if _LARGEFILE64_SOURCE - 0 > 0
struct statvfs64 {
    unsigned long f_bsize;      /* file system block size */
    unsigned long f_frsize;     /* fundamental filesystem block size */
    fsblkcnt64_t f_blocks;      /* total number of blocks on file system in units of f_frsize */
    fsblkcnt64_t f_bfree;       /* total number of free blocks */
    fsblkcnt64_t f_bavail;      /* number of free blocks available to non-privileged process */
    fsfilcnt64_t f_files;       /* total number of file serial numbers */
    fsfilcnt64_t f_ffree;       /* total number of free file serial numbers */
    fsfilcnt64_t f_favail;      /* number of file serial numbers available to non-privileged process */
    unsigned long f_fsid;       /* file system id */
    char f_basetype[16];        /* null terminated name of target file system */
    unsigned long f_flag;       /* bit mask of f_flag values */
    unsigned long f_namemax;    /* maximum filename length */
    unsigned long f_filler[21]; /* padding */
};
#endif

#define ST_RDONLY        0x01U  /* rw read only */
#define ST_NOEXEC        0x02U  /* rw can't exec from filesystem */
#define ST_NOSUID        0x04U  /* rw don't honor setuid bits on fs */
#define ST_NOCREAT       0x08U  /* rw don't allow creat on this fs */
#define ST_OFF32         0x10U  /* rw Limit off_t to 32 bits */
#define ST_NOATIME       0x20U  /* rw don't update times if only atime is dirty */

__BEGIN_DECLS
#if _LARGEFILE64_SOURCE - 0 > 0
extern int statvfs64(const char *__path, struct statvfs64 *__buf);
extern int fstatvfs64(int __fildes, struct statvfs64 *__buf);
#endif

#if defined(__EXT_XOPEN_EX)
extern int statvfs(const char *__path, struct statvfs *__buf) __ALIAS64("statvfs64");
extern int fstatvfs(int __fildes, struct statvfs *__buf) __ALIAS64("fstatvfs64");
#endif

__END_DECLS
#endif
