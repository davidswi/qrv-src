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
 *  x86/string.h
 *
 * This file is for inline optimized string functions
 *

 */

#ifndef _X86_STRING_H_INCLUDED
#define _X86_STRING_H_INCLUDED

#ifndef _STRING_H_DECLARED
#error x86/string.h should not be included directly.
#endif

_C_STD_BEGIN

#if (defined(__GNUC__) || defined(__INTEL_COMPILER)) && defined(__OPTIMIZE__)

#undef __HAVE_ARCH_MEMCPY
#undef __HAVE_ARCH_MEMCMP
#undef __HAVE_ARCH_MEMMOVE
#undef __HAVE_ARCH_MEMCHR
#undef __HAVE_ARCH_MEMSET
#undef __HAVE_ARCH_MEMSCAN

#undef __HAVE_ARCH_STRLEN
#undef __HAVE_ARCH_STRNLEN

#undef __HAVE_ARCH_STRCPY
#undef __HAVE_ARCH_STRNCPY

#undef __HAVE_ARCH_STRCAT
#undef __HAVE_ARCH_STRNCAT

#undef __HAVE_ARCH_STRCMP
#undef __HAVE_ARCH_STRNCMP

#undef __HAVE_ARCH_STRCHR
#undef __HAVE_ARCH_STRRCHR

#undef __HAVE_ARCH_STRTOK
#undef __HAVE_ARCH_STRSTR
#undef __HAVE_ARCH_STRSPN
#undef __HAVE_ARCH_STRCSPN
#undef __HAVE_ARCH_STRPBRK

#endif
_C_STD_END

#endif
