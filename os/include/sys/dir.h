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
 *  sys/dir.h
 *

 */
#ifndef _DIR_H_INCLUDED
#define _DIR_H_INCLUDED

#include <dirent.h>

/* This header is for compat only.  New code should use dirent.h directly */

/*
 * backwards compat from when scandir() and
 * alphsort() operated on struct direct as
 * defined below rather than struct dirent.
	struct direct {
		unsigned long d_fileno;
		unsigned short d_reclen;
		unsigned short d_namlen;
		char d_name[1];
	};
 */
#define direct		dirent	/* map struct direct to struct dirent	*/
#define d_fileno	d_ino 	/* map (struct direct *)->d_fileno to	*/
				/* (struct dirent *)->d_ino		*/

#endif
