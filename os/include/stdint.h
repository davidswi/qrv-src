/**
 * \file stdint.h
 *
 * C99 fixed-width integer types.
 * Maps to QRV internal types from sys/gcc_lp64.h (via sys/platform.h).
 *
 * \author Yuri Zaporozhets <r_tty@yahoo.co.uk>
 * \license Apache-2.0
 */

#ifndef _STDINT_H_INCLUDED
#define _STDINT_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

/* --- Exact-width types --- */
typedef _Int8t      int8_t;
typedef _Uint8t     uint8_t;
typedef _Int16t     int16_t;
typedef _Uint16t    uint16_t;
typedef _Int32t     int32_t;
typedef _Uint32t    uint32_t;
typedef _Int64t     int64_t;
typedef _Uint64t    uint64_t;

/* --- Pointer-width types --- */
typedef _Intptrt    intptr_t;
typedef _Uintptrt   uintptr_t;

/* --- Max-width types --- */
typedef _Int64t     intmax_t;
typedef _Uint64t    uintmax_t;

/* --- Limits --- */
#define INT8_MIN    (-128)
#define INT8_MAX    127
#define UINT8_MAX   255

#define INT16_MIN   (-32768)
#define INT16_MAX   32767
#define UINT16_MAX  65535

#define INT32_MIN   (-2147483647 - 1)
#define INT32_MAX   2147483647
#define UINT32_MAX  4294967295U

#define INT64_MIN   (-9223372036854775807LL - 1)
#define INT64_MAX   9223372036854775807LL
#define UINT64_MAX  18446744073709551615ULL

#define INTPTR_MIN  INT64_MIN
#define INTPTR_MAX  INT64_MAX
#define UINTPTR_MAX UINT64_MAX

#define INTMAX_MIN  INT64_MIN
#define INTMAX_MAX  INT64_MAX
#define UINTMAX_MAX UINT64_MAX

#define SIZE_MAX    UINT64_MAX
#define PTRDIFF_MIN INT64_MIN
#define PTRDIFF_MAX INT64_MAX

#endif
