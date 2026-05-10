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
 *  ftw.h       File tree walk routines
 *

 */

#ifndef _FTW_H_INCLUDED
#define _FTW_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif
#ifndef __STAT_H_INCLUDED
#include <sys/stat.h>
#endif

#define FTW_CHDIR	0x0001      /* chdir() into each directory       */
#define FTW_DEPTH	0x0002      /* report directory after contents   */
#define FTW_MOUNT	0x0004      /* stay within the same mountpoint   */
#define FTW_PHYS	0x0008      /* physical walk (no symlink follow) */

enum {
    FTW_F,                      /* object is a file                  */
    FTW_D,                      /* object is a directory             */
    FTW_DNR,                    /* object is unreadable directory    */
    FTW_DP,                     /* object is a directory (FTW_DEPTH) */
    FTW_NS,                     /* stat details undefined/invalid    */
    FTW_SL,                     /* object is a symlink (FTW_PHYS)    */
    FTW_SLN,                    /* object is broken symlink          */
};

enum {
    FTW_SKR,                    /* skip remainder of directory       */
    FTW_SKD,                    /* do not enter the directory object */
};

struct FTW {
    int base;                   /* offset of object filename in path */
    int level;                  /* depth relative to walk root       */
    int quit;                   /* FTW_SK* action (extension)        */
};

__BEGIN_DECLS
#if _LARGEFILE64_SOURCE - 0 > 0
extern int ftw64(const char *__path,
                 int (*__fn)(const char *__fname, const struct stat64 * __sbuf, int __flag),
                 int __ndirs);
extern int nftw64(const char *__path,
                  int (*__fn)(const char *__fname, const struct stat64 * __sbuf, int __flag,
                              struct FTW * __ftw), int __ndirs, int __flags);
#endif

#if defined(__EXT_XOPEN_EX)
extern int ftw(const char *__path,
               int (*__fn)(const char *__fname, const struct stat * __sbuf, int __flag),
               int __ndirs) __ALIAS64("ftw64");
extern int nftw(const char *__path,
                int (*__fn)(const char *__fname, const struct stat * __sbuf, int __flag,
                            struct FTW * __ftw), int __ndirs, int __flags) __ALIAS64("nftw64");
#endif

__END_DECLS
#endif
