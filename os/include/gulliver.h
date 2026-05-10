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
 *  gulliver.h - Handles endian operations
 *
 * "It is computed that eleven Thousand Persons have, at several Times,
 * suffered Death, rather than submit to break their Eggs at the
 * smaller End. Many hundred large Volumes have been published upon
 * this Controversy ...
 *                             Jonathan Swift, Gulliver's Travels
 *
 *
 */

#ifndef _GULLIVER_H_INCLUDED
#define _GULLIVER_H_INCLUDED

#include <sys/platform.h>
#include <arch/cpu_inline.h>

#ifdef __CPU_ENDIAN_RET16
#define ENDIAN_RET16(__x)		__cpu_endian_ret16(__x)
#else
#define ENDIAN_RET16(__x)		((((__x) >> 8) & 0xff) | \
								(((__x) & 0xff) << 8))
#endif

#ifdef __CPU_ENDIAN_RET32
#define ENDIAN_RET32(__x)		__cpu_endian_ret32(__x)
#else
#define ENDIAN_RET32(__x)		((((__x) >> 24) & 0xff) | \
								(((__x) >> 8) & 0xff00) | \
								(((__x) & 0xff00) << 8) | \
								(((__x) & 0xff) << 24))
#endif

#ifdef __CPU_ENDIAN_RET64
#define ENDIAN_RET64(__x)		__cpu_endian_ret64(__x)
#else
#define ENDIAN_RET64(__x)		((((__x) >> 56) & 0xff) | \
								 (((__x) >> 40) & 0xff00) | \
								 (((__x) >> 24) & 0xff0000) | \
								 (((__x) >>  8) & 0xff000000) | \
								 (((__x) & 0xff000000) <<  8) | \
								 (((__x) & 0xff0000) << 24) | \
								 (((__x) & 0xff00) << 40) | \
								 (((__x) & 0xff) << 56))
#endif

#ifdef __CPU_ENDIAN_SWAP16
#define ENDIAN_SWAP16(__x)		__cpu_endian_swap16(__x)
#else
#define ENDIAN_SWAP16(__x)		(*(_Uint16t *)(__x) = ENDIAN_RET16(*(_Uint16t *)(__x)))
#endif

#ifdef __CPU_ENDIAN_SWAP32
#define ENDIAN_SWAP32(__x)		__cpu_endian_swap32(__x)
#else
#define ENDIAN_SWAP32(__x)		(*(_Uint32t *)(__x) = ENDIAN_RET32(*(_Uint32t *)(__x)))
#endif

#ifdef __CPU_ENDIAN_SWAP64
#define ENDIAN_SWAP64(__x)		__cpu_endian_swap64(__x)
#else
#define ENDIAN_SWAP64(__x)		(*(_Uint64t *)(__x) = ENDIAN_RET64(*(_Uint64t *)(__x)))
#endif

#define ENDIAN_STRINGNAME		"le"

#define ENDIAN_LE16(__x)		(__x)
#define ENDIAN_LE32(__x)		(__x)
#define ENDIAN_LE64(__x)		(__x)
#define ENDIAN_BE16(__x)		ENDIAN_RET16(__x)
#define ENDIAN_BE32(__x)		ENDIAN_RET32(__x)
#define ENDIAN_BE64(__x)		ENDIAN_RET64(__x)

#ifndef __CPU_UNALIGNED_RET16
#define UNALIGNED_RET16(__p)	(((_Uint8t volatile *)(__p))[0] | \
								(((_Uint8t volatile *)(__p))[1] << 8))
#endif

#ifndef __CPU_UNALIGNED_RET32
#define UNALIGNED_RET32(__p)	(((_Uint8t volatile *)(__p))[0] | \
								(((_Uint8t volatile *)(__p))[1] << 8) | \
								(((_Uint8t volatile *)(__p))[2] << 16) | \
								(((_Uint8t volatile *)(__p))[3] << 24))
#endif

#ifndef __CPU_UNALIGNED_RET64
#define UNALIGNED_RET64(__p)	(((_Uint8t volatile *)(__p))[0] | \
								(((_Uint8t volatile *)(__p))[1] << 8) | \
								(((_Uint8t volatile *)(__p))[2] << 16) | \
								((unsigned)(((_Uint8t volatile *)(__p))[3]) << 24) | \
								(((_Uint64t)((_Uint8t volatile *)(__p))[4]) << 32) | \
								(((_Uint64t)((_Uint8t volatile *)(__p))[5]) << 40) | \
								(((_Uint64t)((_Uint8t volatile *)(__p))[6]) << 48) | \
								(((_Uint64t)((_Uint8t volatile *)(__p))[7]) << 56))
#endif

#ifndef __CPU_UNALIGNED_PUT16
#define UNALIGNED_PUT16(__p,__x) (((_Uint8t volatile *)(__p))[0] = (__x) & 0xff, \
								((_Uint8t volatile *)(__p))[1] = ((__x) >> 8) & 0xff)
#endif

#ifndef __CPU_UNALIGNED_PUT32
#define UNALIGNED_PUT32(__p,__x) (((_Uint8t volatile *)(__p))[0] = (__x) & 0xff, \
								((_Uint8t volatile *)(__p))[1] = ((__x) >> 8) & 0xff, \
								((_Uint8t volatile *)(__p))[2] = ((__x) >> 16) & 0xff, \
								((_Uint8t volatile *)(__p))[3] = ((__x) >> 24) & 0xff)
#endif

#ifndef __CPU_UNALIGNED_PUT64
#define UNALIGNED_PUT64(__p,__x) (((_Uint8t volatile *)(__p))[0] = (__x) & 0xff, \
								((_Uint8t volatile *)(__p))[1] = ((__x) >> 8) & 0xff, \
								((_Uint8t volatile *)(__p))[2] = ((__x) >> 16) & 0xff, \
								((_Uint8t volatile *)(__p))[3] = ((__x) >> 24) & 0xff, \
								((_Uint8t volatile *)(__p))[4] = ((__x) >> 32) & 0xff, \
								((_Uint8t volatile *)(__p))[5] = ((__x) >> 40) & 0xff, \
								((_Uint8t volatile *)(__p))[6] = ((__x) >> 48) & 0xff, \
								((_Uint8t volatile *)(__p))[7] = ((__x) >> 56) & 0xff)
#endif

#ifdef __CPU_UNALIGNED_RET16
#define UNALIGNED_RET16(__p)	__cpu_unaligned_ret16(__p)
#endif
#ifdef __CPU_UNALIGNED_RET32
#define UNALIGNED_RET32(__p)	__cpu_unaligned_ret32(__p)
#endif
#ifdef __CPU_UNALIGNED_RET64
#define UNALIGNED_RET64(__p)	__cpu_unaligned_ret64(__p)
#endif
#ifdef __CPU_UNALIGNED_PUT16
#define UNALIGNED_PUT16(__p,__x) __cpu_unaligned_put16((__p),(__x))
#endif
#ifdef __CPU_UNALIGNED_PUT32
#define UNALIGNED_PUT32(__p,__x) __cpu_unaligned_put32((__p),(__x))
#endif
#ifdef __CPU_UNALIGNED_PUT64
#define UNALIGNED_PUT64(__p,__x) __cpu_unaligned_put64((__p),(__x))
#endif

#if 0
#define ENDIAN_CHKMSG(info)	((info)->flags & QRV_MI_ENDIAN_DIFF)
#else
#define ENDIAN_CHKMSG(info) (0)
#endif

__BEGIN_DECLS
#if 0
extern int endian_swap(void *__data, void *__instr);
#else
#define endian_swap(__x, __y)	(0)
#endif
__END_DECLS
#endif
