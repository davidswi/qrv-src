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



/*-
 *  shadow.h       Shadow file operations.
 *

 */

#if !defined _SHADOW_H_INCLUDED
#define _SHADOW_H_INCLUDED

#ifndef _PWD_H_INCLUDED
#include <pwd.h>
#endif

#ifndef _STDIO_H_INCLUDED
#include <stdio.h>
#endif


#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

struct spwd {
    char *sp_namp;              /* name */
    char *sp_pwdp;              /* encrypted password */
    long sp_lstchg;             /* last changed */
    long sp_max;                /* #days (min) to change */
    long sp_min;                /* #days (max) to change */
    long sp_warn;               /* #days to warn */
    long sp_inact;              /* #days of inactivity */
    long sp_expire;             /* date to auto-expire */
    long sp_flag;               /* reserved */
};

#define SPFIELDS 9


#define SHADOW        "/etc/shadow"
#define OSHADOW       "/etc/oshadow"
#define NSHADOW       "/etc/nshadow"

#define PASSWD        "/etc/passwd"
#define OPASSWD        "/etc/opasswd"
#define NPASSWD        "/etc/npasswd"

__BEGIN_DECLS extern struct spwd *fgetspent(FILE * f);
extern struct spwd *getspent(void);
extern struct spwd *getspent_r(struct spwd *result, char *buffer, int buflen);
extern struct spwd *getspnam(char *name);
extern struct spwd *getspnam_r(const char *name, struct spwd *result, char *buffer, int buflen);

extern void endspent(void);
extern int putspent(const struct spwd *, FILE *);
extern void setspent(void);


__END_DECLS
#endif
