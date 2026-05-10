/*
 * QRV Operating System — Platform definitions
 *
 * QRV targets LP64 only (RISC-V 64-bit, x86_64).
 * Little-endian only. No 32-bit, no big-endian.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 */

#ifndef __PLATFORM_H_INCLUDED
#define __PLATFORM_H_INCLUDED

#include <arch/platform.h>
#include <sys/gcc_lp64.h>

#if !defined(__LINT)
#define __LINT(__expr)
#endif

#if !defined(__FLEXARY)
#define __FLEXARY(__type, __name) __type __name[1]
#endif

/*
 * Data model: LP64 only.
 * int=32, long=64, ptr=64.
 */
#if __INT_BITS__ == 32 && __LONG_BITS__ == 64 && __PTR_BITS__ == 64
#define __LP64__ 1
#define __LP64 1
#define _LP64 1
#else
#error QRV-OS requires LP64 (int=32, long=64, ptr=64)
#endif

/*
 * Little-endian bitfield macros.
 * (Big-endian PPC variants removed — QRV is LE-only.)
 */
#define _BITFIELD64L(__start_bit,__value) ((_Uint64t)(__value) << (__start_bit))
#define _BITFIELD32L(__start_bit,__value) ((__value) << (__start_bit))
#define _BITFIELD16L(__start_bit,__value) ((__value) << (__start_bit))
#define _BITFIELD8L(__start_bit,__value)  ((__value) << (__start_bit))

#define _ONEBIT64L(__start_bit) _BITFIELD64L(__start_bit,1)
#define _ONEBIT32L(__start_bit) _BITFIELD32L(__start_bit,1)
#define _ONEBIT16L(__start_bit) _BITFIELD16L(__start_bit,1)
#define _ONEBIT8L(__start_bit)  _BITFIELD8L(__start_bit,1)

/*
 * QRV-OS: all extensions enabled unconditionally.
 * The original QNX headers gated these behind _QNX_SOURCE, _POSIX_SOURCE, etc.
 */
#define __EXT_ANSIC_199012
#define __EXT_ANSIC_199409
#define __EXT_ANSIC_199901
#define __EXT_POSIX1_198808
#define __EXT_POSIX1_199009
#define __EXT_POSIX1_199309
#define __EXT_POSIX1_199506
#define __EXT_POSIX1_200112
#define __EXT_POSIX2
#define __EXT_QNX
#define __EXT_BSD
#define __EXT_XOPEN_EX
#define __EXT_UNIX_MISC
#define __EXT_MATH_199001

/*
 * Integer size helpers.
 */
#define _INT32  int
#define _UINT32 unsigned

#undef __INTPTR_T
#define __INTPTR_T  _Intptrt

#undef __PTRDIFF_T
#define __PTRDIFF_T _Intptrt

#define _LLONG_MAX  0x7fffffffffffffffLL
#define _ULLONG_MAX 0xffffffffffffffffULL

/*
 * Short type aliases (QNX compat).
 */
typedef _Int8t      _int8;
typedef _Int16t     _int16;
typedef _Int32t     _int32;
typedef _Int64t     _int64;
typedef _Intptrt    _intptr;
typedef _Uint8t     _uint8;
typedef _Uint16t    _uint16;
typedef _Uint32t    _uint32;
typedef _Uint64t    _uint64;
typedef _Uintptrt   _uintptr;

/*
 * Physical address types.
 *
 * _Paddr64t / _Paddrt — always 64-bit (LP64-only OS).
 * _Paddr32t — for hardware structures that genuinely use 32-bit addresses
 *             (e.g. some x86 page table entries, legacy DMA).
 */
typedef _Uint64t    _Paddr64t;
typedef _Uint32t    _Paddr32t;
typedef _Paddr64t   _Paddrt;

/* C99 designated initializer helper */
#define STRUCT_FLD(f) .f =

#endif
