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
 * libc.h: generic include file for clib
 *

 */

#ifndef _libc_h
#define _libc_h
#ifndef _STDIO_H_INCLUDED
#include <stdio.h>
#endif
#ifndef _UNISTD_H_INCLUDED
#include <unistd.h>
#endif
#ifndef _STDLIB_H_INCLUDED
#include <stdlib.h>
#endif
#ifndef _CTYPE_H_INCLUDED
#include <ctype.h>
#endif
#ifndef _STRING_H_INCLUDED
#include <string.h>
#endif
#ifndef _SIGNAL_H_INCLUDED
#include <signal.h>
#endif
#ifndef _MALLOC_H_INCLUDED
#include <malloc.h>
#endif
#ifndef _TIME_H_INCLUDED
#include <time.h>
#endif
#ifndef _SETJMP_H_INCLUDED
#include <setjmp.h>
#endif
#ifndef _STDDEF_H_INCLUDED
#include <stddef.h>
#endif
#ifndef _MATH_H_INCLUDED
#include <math.h>
#endif
#ifndef _ERRNO_H_INCLUDED
#include <errno.h>
#endif
#ifndef _FCNTL_H_INCLUDED
#include <fcntl.h>
#endif
#endif
