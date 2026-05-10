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
 *  grp.h   Group operations
 *

 */

#ifndef _GRP_H_INCLUDED
#define _GRP_H_INCLUDED

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

struct group {
    char *gr_name;
    char *gr_passwd;
    gid_t gr_gid;
    char **gr_mem;
};

/*
 *  POSIX 1003.1 Prototypes.
 */

__BEGIN_DECLS extern void endgrent(void);
extern int getgrgid_r(gid_t __gid, struct group *__grp, char *__buffer, size_t __bufsize,
                      struct group **__result);
extern int getgrnam_r(const char *__name, struct group *__grp, char *__buffer, size_t __bufsize,
                      struct group **__result);
extern struct group *getgrnam(const char *__name);
extern struct group *getgrgid(gid_t __gid);
extern struct group *getgrent(void);
extern int initgroups(const char *__name, gid_t __basegid);
extern void setgrent(void);

__END_DECLS
#endif
