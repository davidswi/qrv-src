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
 *  utsname.h   UTSNAME info
 *

 */
#ifndef __UTSNAME_H_INCLUDED

#ifndef __TYPES_H_INCLUDED
 #include <sys/types.h>
#endif

#define _SYSNAME_SIZE		(256 + 1)

struct utsname {
    char    sysname[_SYSNAME_SIZE],	/* SI_SYSNAME */
            nodename[_SYSNAME_SIZE],	/* SI_HOSTNAME */
            release[_SYSNAME_SIZE],	/* SI_RELEASE */
            version[_SYSNAME_SIZE],	/* SI_VERSION */
            machine[_SYSNAME_SIZE];	/* SI_MACHINE */
};

__BEGIN_DECLS

extern int  uname( struct utsname *__name );

__END_DECLS

#define __UTSNAME_H_INCLUDED
#endif
