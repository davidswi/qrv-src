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
 *  sys/param.h
 */

#ifndef PARAM_H_INCLUDED
#define PARAM_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS

#include <time.h>
#include <limits.h>

#ifndef HZ
#define HZ				_sysconf(3)         /* 3 == _SC_CLK_TCK */
#endif

#define MAXHOSTNAMELEN	256		/* Should match _SYSNAME_SIZE in sys/utsname.h */

#ifndef MAXPATHLEN
#ifdef PATH_MAX
#define MAXPATHLEN		PATH_MAX
#else
#define MAXPATHLEN		_POSIX_PATH_MAX
#endif
#endif

#ifndef MAXSYMLINKS
#ifdef SYMLOOP_MAX
#define MAXSYMLINKS		SYMLOOP_MAX
#else
#define MAXSYMLINKS		_POSIX_SYMLOOP_MAX
#endif
#endif

#ifndef NBBY
#define NBBY			CHAR_BIT
#endif

#ifndef NCARGS
#ifdef ARG_MAX
#define	NCARGS			ARG_MAX
#else
#define NCARGS			_POSIX_ARG_MAX 	/* max bytes for an exec function */
#endif
#endif

#define LITTLE_ENDIAN 1234 /* LSB first */
#define BIG_ENDIAN    4321 /* MSB first */

#define BYTE_ORDER LITTLE_ENDIAN

__END_DECLS

#endif
