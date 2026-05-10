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
 *  termcap.h
 *

 *
 */
#ifndef __TERMCAP_H_INCLUDED
#define __TERMCAP_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS
extern int tgetent(char *, char *);
extern char *tgetstr(char *, char **);
extern int tgetnum(char *);
extern int tgetflag(char *);
extern char *tgoto(char *, int, int);
extern int tputs(char *, int, int (*)(int));

extern char PC;
extern char *BC;
extern char *UP;
extern short ospeed;

__END_DECLS
#endif
