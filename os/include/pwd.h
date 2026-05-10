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
 *  pwd.h       Password operations
 *

 */
#ifndef _PWD_H_INCLUDED
#define _PWD_H_INCLUDED

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

struct passwd {
    char *pw_name;              /*  User's login name           */
    char *pw_passwd;
    uid_t pw_uid;               /*  User ID number              */
    gid_t pw_gid;               /*  Group ID number             */
    char *pw_age;
    char *pw_comment;
    char *pw_gecos;
    char *pw_dir;               /*  Initial Working Directory   */
    char *pw_shell;             /*  Initial User Program        */
};

__BEGIN_DECLS
/*
 *  POSIX 1003.1 Prototypes.
 */
#ifdef __EXT_POSIX1_198808
extern struct passwd *getpwent(void);
extern struct passwd *getpwnam(const char *name);
extern struct passwd *getpwuid(uid_t uid);
extern void endpwent(void);
extern void setpwent(void);
#endif
#ifdef __EXT_POSIX1_199506
extern int getpwnam_r(const char *name, struct passwd *pwd, char *buffer, size_t bufsize,
                      struct passwd **result);
extern int getpwuid_r(uid_t uid, struct passwd *pwd, char *buffer, size_t bufsize,
                      struct passwd **result);
#endif
#ifdef __EXT_UNIX_MISC
extern int getpwent_r(struct passwd *pwd, char *buffer, int bufsize, struct passwd **result);
#endif

__END_DECLS
#endif
