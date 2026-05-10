/*
 * QRV System Shell, based on mksh
 *
 * Typed/checked integer arithmetic toolkit.
 *
 * Floor: C11 + <stdint.h> + LP64.  No MSVC __int64, no 4.4BSD quad_t,
 * no CHERI, no 16-bit small-system mode, no Win32 ssize_t shim, no
 * RSIZE_MAX.  Pulls only <limits.h> + <sys/types.h>; the caller has
 * already included "mbsdcc.h" and <stdint.h> via sh.h.
 *
 * Includes (must already be in scope):
 *  <sys/types.h>       POSIX off_t / ssize_t
 *  <stdint.h>          intmax_t / uintmax_t / SIZE_MAX / PTRDIFF_MAX
 *                      / UINTPTR_MAX / INTMAX_MAX / etc.
 *  "mbsdcc.h"          mbCTA, mbccCTA
 *
 * cpp knobs (set in sh.h before include):
 *  MBSDINT_H_WANT_PTR_IN_SIZET=1   ensure pointers fit size_t
 *  MBSDINT_H_WANT_SIZET_IN_LONG=1  ensure size_t fits long
 *  MBSDINT_H_WANT_INT32=1          ensure unsigned int >= 32 bit
 *  MBSDINT_H_WANT_SAFEC=1          ensure two's complement
 *
 * Copyright (c) 19xx pdksh authors
 * Copyright (c) 2002-2025 Thorsten Glaser <tg@mirbsd.org>
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef SYSKERN_MBSDINT_H
#define SYSKERN_MBSDINT_H 1

#include <limits.h>

/* ============================================================
 * Section 1.  Type-introspection / mask primitives.
 * ============================================================ */

#define mbiMASK_bitmax 279

#define mbiCTA_TYPE_MBIT(nm, ty)                                                           \
    mbccCTA(ctatm_##nm, (sizeof(ty) <= (mbiMASK_bitmax / (CHAR_BIT))))

/* type kind (compile-time and runtime) */
#define mbiTYPE_ISF(type)               (!!(0 + (int)(2 * (type)0.5)))
#define mbiTYPE_ISU(type)               ((type) - 1 > (type)0)

/* type limits */
#define mbiTYPE_UMAX(type)              ((type) ~(type)0U)
#define mbiTYPE_UBITS(type)             mbiMASK_BITS(mbiTYPE_UMAX(type))

/* bit-count of a (2^n - 1) value, by Hallvard B Furuseth (≤2039 bit) */
#define mbiMASK__lh(maxv)               ((maxv) / ((maxv) % 255 + 1) / 255 % 255 * 8)
#define mbiMASK__rh(maxv)               (7 - 86 / ((maxv) % 255 + 12))
#define mbiMASK__BITS(maxv)             (mbiMASK__lh(maxv) + mbiMASK__rh(maxv))
#define mbiMASK__type(maxv)             (mbiMASK__lh(maxv) + (int)mbiMASK__rh(maxv))
#define mbiMASK_BITS(maxv)              (0U + (unsigned int)mbiMASK__type(maxv))

/* ensure v is a positive (2^n - 1) value, up to 279 bits */
#define mbiMASK_CHK(v)                  ((v) > 0 ? mbi_maskchk31_1((v)) : 0)
#define mbi_maskchks(v, m, o, n)        (v <= m ? o : ((v & m) == m) && n)
#define mbi_maskchk31s(v, n)            mbi_maskchks(v, 0x7FFFFFFFUL, mbi_maskchk16(v), n)
#define mbi_maskchk31_1(v)              mbi_maskchk31s(v, mbi_maskchk31_2(v >> 31))
#define mbi_maskchk31_2(v)              mbi_maskchk31s(v, mbi_maskchk31_3(v >> 31))
#define mbi_maskchk31_3(v)              mbi_maskchk31s(v, mbi_maskchk31_4(v >> 31))
#define mbi_maskchk31_4(v)              mbi_maskchk31s(v, mbi_maskchk31_5(v >> 31))
#define mbi_maskchk31_5(v)              mbi_maskchk31s(v, mbi_maskchk31_6(v >> 31))
#define mbi_maskchk31_6(v)              mbi_maskchk31s(v, mbi_maskchk31_7(v >> 31))
#define mbi_maskchk31_7(v)              mbi_maskchk31s(v, mbi_maskchk31_8(v >> 31))
#define mbi_maskchk31_8(v)              mbi_maskchk31s(v, mbi_maskchk31_9(v >> 31))
#define mbi_maskchk31_9(v)              (v <= 0x7FFFFFFFUL && mbi_maskchk16(v))
#define mbi_maskchk16(v)                mbi_maskchks(v, 0xFFFFU, mbi_maskchk8(v),          \
                                                     mbi_maskchk8(v >> 16))
#define mbi_maskchk8(v)                 mbi_maskchks(v, 0xFFU, mbi_maskchk4(v),            \
                                                     mbi_maskchk4(v >> 8))
#define mbi_maskchk4(v)                 mbi_maskchks(v, 0xFU, mbi_maskchkF(v),             \
                                                     mbi_maskchkF(v >> 4))
#define mbi_maskchkF(v)                 (v == 0xF || v == 7 || v == 3 || v == 1 || !v)

/* ============================================================
 * Section 2.  size_t / ssize_t / huge / pointer-uint typedefs.
 * ============================================================ */

/* keep object sizes within ptrdiff_t-representable range */
#if (SIZE_MAX) < (PTRDIFF_MAX)
#define mbiSIZE_MAX                     ((size_t)SIZE_MAX)
#else
#define mbiSIZE_MAX                     ((size_t)PTRDIFF_MAX)
#define mbiRSZCHK                       PTRDIFF_MAX
#endif

#define mbiSIZE_S                       ssize_t
#define mbiSIZE_U                       size_t
#define mbiSIZE_P(c)                    "z" #c
#define mbiSIZE_PV(v)                   ((mbiSIZE_U)(v))

/* update mbsdcc.h forward */
#undef mbccSIZE_MAX
#define mbccSIZE_MAX                    mbiSIZE_MAX

/* widest integer (C11 mandates intmax_t in <stdint.h>) */
#define mbiHUGE_S                       intmax_t
#define mbiHUGE_S_MIN                   INTMAX_MIN
#define mbiHUGE_S_MAX                   INTMAX_MAX
#define mbiHUGE_U                       uintmax_t
#define mbiHUGE_U_MAX                   UINTMAX_MAX
#define mbiHUGE_P(c)                    PRI##c##MAX

/* integer that holds a pointer (C11 + LP64 → uintptr_t always present) */
#define mbiPTR_U                        uintptr_t
#define mbiPTR_U_MAX                    UINTPTR_MAX

/* two's-complement detection */
#undef mbiSAFECOMPLEMENT
#if ((SCHAR_MIN) == -(SCHAR_MAX))
#define mbiSAFECOMPLEMENT 0
#elif ((SCHAR_MIN) + 1 == -(SCHAR_MAX))
#define mbiSAFECOMPLEMENT 1
#endif

/* ============================================================
 * Section 3.  Compile-time sanity checks.
 * ============================================================ */

mbCTA_BEG(mbsdint_h);
/* compiler (in)sanity, from autoconf */
#define mbiCTf(x) 'x'
mbCTA(xlc6, mbiCTf(a) == 'x');
#undef mbiCTf
mbCTA(osf4, '\x00' == 0);

/* C base types */
mbCTA(basic_char_smask, mbiMASK_CHK(SCHAR_MAX));
mbCTA(basic_char_umask, mbiMASK_CHK(UCHAR_MAX));
mbCTA(basic_char,
      sizeof(char) == 1 && (CHAR_BIT) >= 7 && (CHAR_BIT) < 2040 &&
          (((CHAR_MAX) == (SCHAR_MAX) && (CHAR_MIN) == (SCHAR_MIN)) ||
           ((CHAR_MAX) == (UCHAR_MAX) && (CHAR_MIN) == 0)) &&
          mbiTYPE_UMAX(unsigned char) == (UCHAR_MAX) && sizeof(signed char) == 1 &&
          sizeof(unsigned char) == 1 && mbiTYPE_UBITS(unsigned char) >= 8 &&
          (SCHAR_MIN) < 0 && ((SCHAR_MIN) == -(SCHAR_MAX) || (SCHAR_MIN) + 1 == -(SCHAR_MAX)) &&
          mbiTYPE_UBITS(unsigned char) == (unsigned int)(CHAR_BIT));
#ifndef mbiSAFECOMPLEMENT
mbCTA(basic_char_complement, /* fail */ 0);
#endif

mbiCTA_TYPE_MBIT(short, short);
mbiCTA_TYPE_MBIT(ushort, unsigned short);
mbiCTA_TYPE_MBIT(int, int);
mbiCTA_TYPE_MBIT(uint, unsigned int);
mbiCTA_TYPE_MBIT(long, long);
mbiCTA_TYPE_MBIT(ulong, unsigned long);
mbiCTA_TYPE_MBIT(llong, long long);
mbiCTA_TYPE_MBIT(ullong, unsigned long long);
mbiCTA_TYPE_MBIT(imax, intmax_t);
mbiCTA_TYPE_MBIT(uimax, uintmax_t);
mbiCTA_TYPE_MBIT(uhuge, mbiHUGE_U);
mbiCTA_TYPE_MBIT(uptr, mbiPTR_U);

mbCTA(basic_short_smask, mbiMASK_CHK(SHRT_MAX));
mbCTA(basic_short_umask, mbiMASK_CHK(USHRT_MAX));
mbCTA(basic_short,
      mbiTYPE_UMAX(unsigned short) == (USHRT_MAX) && mbiTYPE_UBITS(unsigned short) >= 16 &&
          (SHRT_MIN) < 0 && ((SHRT_MIN) == -(SHRT_MAX) || (SHRT_MIN) + 1 == -(SHRT_MAX)) &&
          ((SHRT_MIN) == -(SHRT_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          sizeof(short) >= sizeof(signed char) &&
          sizeof(unsigned short) >= sizeof(unsigned char) &&
          mbiMASK_BITS(SHRT_MAX) >= mbiMASK_BITS(SCHAR_MAX) &&
          mbiMASK_BITS(SHRT_MAX) < mbiMASK_BITS(mbiHUGE_S_MAX) &&
          mbiMASK_BITS(USHRT_MAX) >= mbiMASK_BITS(UCHAR_MAX) &&
          mbiMASK_BITS(USHRT_MAX) < mbiMASK_BITS(mbiHUGE_U_MAX) &&
          sizeof(short) == sizeof(unsigned short));

mbCTA(basic_int_smask, mbiMASK_CHK(INT_MAX));
mbCTA(basic_int_umask, mbiMASK_CHK(UINT_MAX));
mbCTA(basic_int,
      mbiTYPE_UMAX(unsigned int) == (UINT_MAX) && mbiTYPE_UBITS(unsigned int) >= 16 &&
          (INT_MIN) < 0 && ((INT_MIN) == -(INT_MAX) || (INT_MIN) + 1 == -(INT_MAX)) &&
          ((INT_MIN) == -(INT_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          sizeof(int) >= sizeof(short) &&
          sizeof(unsigned int) >= sizeof(unsigned short) &&
          mbiMASK_BITS(INT_MAX) >= mbiMASK_BITS(SHRT_MAX) &&
          mbiMASK_BITS(INT_MAX) <= mbiMASK_BITS(mbiHUGE_S_MAX) &&
          mbiMASK_BITS(UINT_MAX) >= mbiMASK_BITS(USHRT_MAX) &&
          mbiMASK_BITS(UINT_MAX) <= mbiMASK_BITS(mbiHUGE_U_MAX) &&
          sizeof(int) == sizeof(unsigned int));

mbCTA(basic_long_smask, mbiMASK_CHK(LONG_MAX));
mbCTA(basic_long_umask, mbiMASK_CHK(ULONG_MAX));
mbCTA(basic_long,
      mbiTYPE_UMAX(unsigned long) == (ULONG_MAX) && mbiTYPE_UBITS(unsigned long) >= 32 &&
          (LONG_MIN) < 0 && ((LONG_MIN) == -(LONG_MAX) || (LONG_MIN) + 1 == -(LONG_MAX)) &&
          ((LONG_MIN) == -(LONG_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          sizeof(long) >= sizeof(int) && sizeof(unsigned long) >= sizeof(unsigned int) &&
          mbiMASK_BITS(LONG_MAX) >= mbiMASK_BITS(INT_MAX) &&
          mbiMASK_BITS(LONG_MAX) <= mbiMASK_BITS(mbiHUGE_S_MAX) &&
          mbiMASK_BITS(ULONG_MAX) >= mbiMASK_BITS(UINT_MAX) &&
          mbiMASK_BITS(ULONG_MAX) <= mbiMASK_BITS(mbiHUGE_U_MAX) &&
          sizeof(long) == sizeof(unsigned long));

mbCTA(basic_llong_smask, mbiMASK_CHK(LLONG_MAX));
mbCTA(basic_llong_umask, mbiMASK_CHK(ULLONG_MAX));
mbCTA(basic_llong,
      mbiTYPE_UMAX(unsigned long long) == (ULLONG_MAX) &&
          mbiTYPE_UBITS(unsigned long long) >= 64 && (LLONG_MIN) < 0 &&
          ((LLONG_MIN) == -(LLONG_MAX) || (LLONG_MIN) + 1 == -(LLONG_MAX)) &&
          ((LLONG_MIN) == -(LLONG_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          sizeof(long long) >= sizeof(long) &&
          sizeof(unsigned long long) >= sizeof(unsigned long) &&
          sizeof(long long) <= sizeof(mbiHUGE_S) &&
          sizeof(unsigned long long) <= sizeof(mbiHUGE_U) &&
          mbiMASK_BITS(LLONG_MAX) >= mbiMASK_BITS(LONG_MAX) &&
          mbiMASK_BITS(LLONG_MAX) <= mbiMASK_BITS(mbiHUGE_S_MAX) &&
          mbiMASK_BITS(ULLONG_MAX) >= mbiMASK_BITS(ULONG_MAX) &&
          mbiMASK_BITS(ULLONG_MAX) <= mbiMASK_BITS(mbiHUGE_U_MAX) &&
          sizeof(long long) == sizeof(unsigned long long));

mbCTA(basic_imax_smask, mbiMASK_CHK(INTMAX_MAX));
mbCTA(basic_imax_umask, mbiMASK_CHK(UINTMAX_MAX));
mbCTA(basic_imax,
      !mbiTYPE_ISF(uintmax_t) && !mbiTYPE_ISF(intmax_t) && mbiTYPE_ISU(uintmax_t) &&
          !mbiTYPE_ISU(intmax_t) && mbiTYPE_UMAX(uintmax_t) == (UINTMAX_MAX) &&
          mbiTYPE_UBITS(uintmax_t) >= 32 && (INTMAX_MIN) < 0 &&
          ((INTMAX_MIN) == -(INTMAX_MAX) || (INTMAX_MIN) + 1 == -(INTMAX_MAX)) &&
          ((INTMAX_MIN) == -(INTMAX_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          sizeof(intmax_t) >= sizeof(long) && sizeof(uintmax_t) >= sizeof(unsigned long) &&
          mbiMASK_BITS(INTMAX_MAX) >= mbiMASK_BITS(LLONG_MAX) &&
          mbiMASK_BITS(UINTMAX_MAX) >= mbiMASK_BITS(ULLONG_MAX) &&
          sizeof(intmax_t) >= sizeof(long long) &&
          sizeof(uintmax_t) >= sizeof(unsigned long long) &&
          sizeof(intmax_t) == sizeof(uintmax_t));

mbCTA(basic_huge_smask, mbiMASK_CHK(mbiHUGE_S_MAX));
mbCTA(basic_huge_umask, mbiMASK_CHK(mbiHUGE_U_MAX));
mbCTA(basic_huge,
      !mbiTYPE_ISF(mbiHUGE_U) && !mbiTYPE_ISF(mbiHUGE_S) && mbiTYPE_ISU(mbiHUGE_U) &&
          !mbiTYPE_ISU(mbiHUGE_S) && mbiTYPE_UMAX(mbiHUGE_U) == (mbiHUGE_U_MAX) &&
          (mbiHUGE_S_MIN) < 0 &&
          ((mbiHUGE_S_MIN) == -(mbiHUGE_S_MAX) || (mbiHUGE_S_MIN) + 1 == -(mbiHUGE_S_MAX)) &&
          ((mbiHUGE_S_MIN) == -(mbiHUGE_S_MAX)) == ((SCHAR_MIN) == -(SCHAR_MAX)) &&
          mbiMASK_BITS(mbiHUGE_S_MAX) >= mbiMASK_BITS(LONG_MAX) &&
          mbiMASK_BITS(mbiHUGE_U_MAX) >= mbiMASK_BITS(ULONG_MAX) &&
          sizeof(mbiHUGE_S) == sizeof(mbiHUGE_U));

/* off_t (POSIX) */
mbCTA(basic_offt,
      sizeof(off_t) >= sizeof(int) && sizeof(off_t) <= sizeof(mbiHUGE_S) &&
          !mbiTYPE_ISF(off_t) && !mbiTYPE_ISU(off_t));

/* ptrdiff_t / size_t / ssize_t (C99 + POSIX) */
mbCTA(basic_ptrdifft,
      sizeof(ptrdiff_t) >= sizeof(int) && sizeof(ptrdiff_t) <= sizeof(mbiHUGE_S) &&
          !mbiTYPE_ISF(ptrdiff_t) && !mbiTYPE_ISU(ptrdiff_t));
mbCTA(basic_ptrdifft_mask, mbiMASK_CHK(PTRDIFF_MAX));
mbCTA(basic_ptrdifft_max,
      mbiMASK_BITS(PTRDIFF_MAX) >= mbiMASK_BITS(INT_MAX) &&
          mbiMASK_BITS(PTRDIFF_MAX) <= mbiMASK_BITS(mbiHUGE_S_MAX) &&
          ((mbiHUGE_S)(PTRDIFF_MAX) == (mbiHUGE_S)(ptrdiff_t)(PTRDIFF_MAX)));

mbCTA(basic_sizet,
      sizeof(size_t) >= sizeof(unsigned int) && sizeof(size_t) <= sizeof(mbiHUGE_U) &&
          !mbiTYPE_ISF(size_t) && mbiTYPE_ISU(size_t) &&
          mbiTYPE_UBITS(size_t) >= mbiMASK_BITS(UINT_MAX) &&
          mbiTYPE_UBITS(size_t) <= mbiMASK_BITS(mbiHUGE_U_MAX));
mbCTA(basic_sizet_mask, mbiMASK_CHK(SIZE_MAX));
mbCTA(basic_sizet_max,
      mbiMASK_BITS(SIZE_MAX) >= mbiMASK_BITS(USHRT_MAX) &&
          mbiMASK_BITS(SIZE_MAX) <= mbiTYPE_UBITS(size_t) &&
          ((mbiHUGE_U)(SIZE_MAX) == (mbiHUGE_U)(size_t)(SIZE_MAX)));
mbCTA(basic_sizet_P,
      sizeof(size_t) <= sizeof(mbiSIZE_U) && mbiTYPE_UBITS(size_t) <= mbiTYPE_UBITS(mbiSIZE_U));

#ifdef mbiRSZCHK
mbCTA(smax_range, (0U + (mbiRSZCHK)) <= (0U + (mbiHUGE_U_MAX)));
mbCTA(smax_check, ((mbiHUGE_U)(mbiRSZCHK) == (mbiHUGE_U)(size_t)(mbiRSZCHK)));
#undef mbiRSZCHK
#endif

mbCTA(basic_ssizet_mask, mbiMASK_CHK(SSIZE_MAX));
mbCTA(basic_ssizet,
      sizeof(ssize_t) == sizeof(size_t) && !mbiTYPE_ISF(ssize_t) && !mbiTYPE_ISU(ssize_t) &&
          mbiMASK_BITS(SSIZE_MAX) >= mbiMASK_BITS(INT_MAX) &&
          mbiMASK_BITS(SSIZE_MAX) <= mbiMASK_BITS(mbiHUGE_S_MAX) &&
          ((mbiHUGE_S)(SSIZE_MAX) == (mbiHUGE_S)(ssize_t)(SSIZE_MAX)) &&
          mbiMASK_BITS(SSIZE_MAX) < mbiTYPE_UBITS(size_t));
mbCTA(basic_ssizet_sizet, mbiMASK_BITS(SSIZE_MAX) <= mbiMASK_BITS(SIZE_MAX));

/* uintptr_t (C99) */
mbCTA(basic_uintptr_mask, mbiMASK_CHK(UINTPTR_MAX));
mbCTA(basic_uintptr,
      sizeof(uintptr_t) >= sizeof(ptrdiff_t) && sizeof(uintptr_t) >= sizeof(size_t) &&
          sizeof(uintptr_t) <= sizeof(mbiHUGE_U) && !mbiTYPE_ISF(uintptr_t) &&
          mbiTYPE_ISU(uintptr_t) && mbiMASK_BITS(UINTPTR_MAX) == mbiTYPE_UBITS(uintptr_t) &&
          ((mbiHUGE_U)(UINTPTR_MAX) == (mbiHUGE_U)(uintptr_t)(UINTPTR_MAX)) &&
          mbiTYPE_UBITS(uintptr_t) >= mbiMASK_BITS(UINT_MAX) &&
          ((mbiHUGE_U)(UINTPTR_MAX) >= (mbiHUGE_U)(mbiSIZE_MAX)) &&
          mbiTYPE_UBITS(uintptr_t) >= mbiTYPE_UBITS(size_t) &&
          mbiTYPE_UBITS(uintptr_t) <= mbiMASK_BITS(mbiHUGE_U_MAX));
mbCTA(basic_uintptr_pdt, mbiMASK_BITS(UINTPTR_MAX) >= mbiMASK_BITS(PTRDIFF_MAX));
mbCTA(basic_uintptr_sizet, mbiMASK_BITS(UINTPTR_MAX) >= mbiMASK_BITS(SIZE_MAX));

/* signed and unsigned of equal width */
mbCTA(vbits_char, mbiMASK_BITS(UCHAR_MAX) == mbiMASK_BITS(SCHAR_MAX) + 1U);
mbCTA(vbits_short, mbiMASK_BITS(USHRT_MAX) == mbiMASK_BITS(SHRT_MAX) + 1U);
mbCTA(vbits_int, mbiMASK_BITS(UINT_MAX) == mbiMASK_BITS(INT_MAX) + 1U);
mbCTA(vbits_long, mbiMASK_BITS(ULONG_MAX) == mbiMASK_BITS(LONG_MAX) + 1U);
mbCTA(vbits_llong, mbiMASK_BITS(ULLONG_MAX) == mbiMASK_BITS(LLONG_MAX) + 1U);
mbCTA(vbits_imax, mbiMASK_BITS(UINTMAX_MAX) == mbiMASK_BITS(INTMAX_MAX) + 1U);
mbCTA(vbits_huge, mbiMASK_BITS(mbiHUGE_U_MAX) == mbiMASK_BITS(mbiHUGE_S_MAX) + 1U);
mbCTA(vbits_size, mbiTYPE_UBITS(size_t) == mbiMASK_BITS(SSIZE_MAX) + 1U);
mbCTA(vbits_iptr, mbiMASK_BITS(UINTPTR_MAX) == mbiMASK_BITS(PTRDIFF_MAX) + 1U);

/* size_t containment relationships */
mbCTA(sizet_minint, sizeof(size_t) >= sizeof(int));
mbCTA(sizet_minlong, sizeof(size_t) >= sizeof(long));
#ifdef MBSDINT_H_WANT_SIZET_IN_LONG
mbCTA(sizet_inulong, sizeof(size_t) <= sizeof(long));
#endif
mbCTA(sizet_ptrdiff, sizeof(size_t) == sizeof(ptrdiff_t));
mbCTA(sizet_ssize, sizeof(size_t) == sizeof(ssize_t));
mbCTA(sizet_mbiPTRU,
      sizeof(mbiPTR_U) == sizeof(size_t) && mbiTYPE_UBITS(mbiPTR_U) == mbiTYPE_UBITS(size_t));
mbCTA(sizet_uintptr, sizeof(size_t) == sizeof(uintptr_t));

/* user-requested extra checks */
#ifdef MBSDINT_H_WANT_INT32
mbCTA(user_int32, mbiTYPE_UBITS(unsigned int) >= 32);
#endif
#ifdef MBSDINT_H_WANT_SAFEC
mbCTA(user_safec, mbiSAFECOMPLEMENT == 1);
#endif
#ifdef MBSDINT_H_WANT_PTR_IN_SIZET
mbCTA(sizet_voidptr, sizeof(size_t) == sizeof(void *));
mbCTA(sizet_sintptr, sizeof(size_t) == sizeof(int *));
mbCTA(sizet_funcptr, sizeof(size_t) == sizeof(void (*)(void)));
#endif

mbCTA_END(mbsdint_h);

/* ============================================================
 * Section 4.  Arithmetic toolkit (pure preprocessor, OS-agnostic).
 *
 * Key:   O = operation, A = arithmetic, M* = masking
 *        U = unsigned, S = signed, m = magnitude
 *        VZ = sign (Vorzeichen) 0=positive, 1=negative
 *        v = value, ut = unsigned type, st = signed type
 *        CA = checked arithmetic, requires #define mbiCfail
 *        K = manual two's complement in unsigned vars
 *
 * Masks: HM = half mask (signed _MAX, e.g. 0x7FFFFFFFUL)
 *        FM = full mask (e.g. ULONG_MAX)
 * ============================================================ */

/* basic cast helpers */
#define mbiUI(v)                        (0U + (v))
#define mbiUP(ut, v)                    mbiUI((ut)(v))
#define mbiSP(st, v)                    (0 + ((st)(v)))

/* masking */
#define mbiMM(ut, tM, v)                mbiOU(ut, (v), &, (tM))

/* unary op */
#define mbiOS1(st, op, v)               ((st)(op mbiSP(st, (v))))
#define mbiOU1(ut, op, v)               ((ut)(op mbiUP(ut, (v))))
#define mbiMO1(ut, tM, op, v)           mbiMM(ut, (tM), mbiOU1(ut, op, (v)))

/* binary op / comparison */
#define mbiOS(st, l, op, r)             ((st)(mbiSP(st, (l)) op mbiSP(st, (r))))
#define mbiOU(ut, l, op, r)             ((ut)(mbiUP(ut, (l)) op mbiUP(ut, (r))))
#define mbiMO(ut, tM, l, op, r)         mbiMM(ut, (tM), mbiOU(ut, (l), op, (r)))

#define mbiOshl(ut, l, r)               ((ut)(mbiUP(ut, (l)) << (r)))
#define mbiOshr(ut, l, r)               ((ut)(mbiUP(ut, (l)) >> (r)))

#define mbiCOS(st, l, op, r)            (!!(mbiSP(st, (l)) op mbiSP(st, (r))))
#define mbiCOU(ut, l, op, r)            (!!(mbiUP(ut, (l)) op mbiUP(ut, (r))))

/* ternary */
#define mbiOT(t, w, j, n)               ((w) ? (t)(j) : (t)(n))
#define mbiMOT(ut, tM, w, j, n)         mbiMM(ut, (tM), mbiOT(ut, (w), (j), (n)))

/* helpers */
#define mbiOUneg(ut, v)                 mbiOU1(ut, -, (v))

/* manual two's complement in unsigned arithmetic */

/* 1. obtain sign of encoded value */
#define mbiA_S2VZ(v)                    ((v) < 0)
#define mbiA_U2VZ(ut, HM, v)            mbiCOU(ut, (v), >, (HM))
#define mbiMA_U2VZ(ut, FM, HM, v)       mbiCOU(ut, mbiMM(ut, (FM), (v)), >, (HM))

/* 2. cast between unsigned(two's complement) and signed(native) */
#define mbiA_U2S(ut, st, HM, v)                                                            \
    mbiOT(st, mbiA_U2VZ(ut, (HM), (v)),                                                    \
          mbiOS(st, mbiOS1(st, -, mbiOU1(ut, ~, (v))), -, 1), (v))
#define mbiMA_U2S(ut, st, FM, HM, v)                                                       \
    mbiOT(st, mbiMA_U2VZ(ut, (FM), (HM), (v)),                                             \
          mbiOS(st, mbiOS1(st, -, mbiMO1(ut, (HM), ~, (v))), -, 1), mbiMM(ut, (HM), (v)))

#define mbiA_S2U(ut, st, v)                                                                \
    mbiOT(ut, mbiA_S2VZ(v), mbiOU1(ut, ~, mbiOS1(st, -, mbiOS(st, (v), +, 1))), (v))
#define mbiMA_S2U(ut, st, FM, v)        mbiMM(ut, (FM), mbiA_S2U(ut, st, (v)))

/* 3. signed(native) or unsigned(manual) → magnitude */
#define mbiA_S2M(ut, st, v)                                                                \
    mbiOT(ut, mbiA_S2VZ(v),                                                                \
          mbiOU(ut, mbiOS1(st, -, mbiOS(st, (v), +, 1)), +, 1U), (v))
#define mbiMA_S2M(ut, st, HM, v)                                                           \
    mbiOT(ut, mbiA_S2VZ(v),                                                                \
          mbiOU(ut, mbiMM(ut, (HM), mbiOS1(st, -, mbiOS(st, (v), +, 1))), +, 1U),          \
          mbiMM(ut, (HM), (v)))

#define mbiA_U2M(ut, HM, v)                                                                \
    mbiOT(ut, mbiA_U2VZ(ut, (HM), (v)), mbiOUneg(ut, (v)), (v))
#define mbiMA_U2M(ut, FM, HM, v)                                                           \
    mbiOT(ut, mbiMA_U2VZ(ut, (FM), (HM), (v)),                                             \
          mbiOU(ut, mbiMO1(ut, (HM), ~, (v)), +, 1U), mbiMM(ut, (HM), (v)))

/* 4a. signbit + magnitude → signed(native) */
#define mbiA_VZM2S(ut, st, vz, m)                                                          \
    mbiOT(st, (vz) && ((m) > 0U),                                                          \
          mbiOS(st, mbiOS1(st, -, mbiOU(ut, (m), -, 1U)), -, 1), (m))
#define mbiMA_VZM2S(ut, st, FM, HM, vz, m)                                                 \
    mbiOT(st, (vz) && (mbiMM(ut, (FM), (m)) > 0U),                                         \
          mbiOS(st, mbiOS1(st, -, mbiMO(ut, (HM), (m), -, 1U)), -, 1),                     \
          mbiMM(ut, (HM), (m)))

/* 4b. signbit + magnitude → unsigned(two's complement) */
#define mbiA_VZM2U(ut, HM, vz, m)                                                          \
    mbiOT(ut, (vz) && ((m) > 0U),                                                          \
          mbiOU1(ut, ~, mbiMO(ut, (HM), (m), -, 1U)), mbiMM(ut, (HM), (m)))
#define mbiMA_VZM2U(ut, FM, HM, vz, m)                                                     \
    mbiOT(ut, (vz) && (mbiMM(ut, (FM), (m)) > 0U),                                         \
          mbiMO1(ut, (FM), ~, mbiMO(ut, (HM), (m), -, 1U)), mbiMM(ut, (HM), (m)))

/* 4c. signbit + unsigned → unsigned(two's complement)  (= NEG) */
#define mbiA_VZU2U(ut, vz, m)           mbiOT(ut, (vz), mbiOUneg(ut, (m)), (m))
#define mbiMA_VZU2U(ut, FM, vz, u)      mbiMM(ut, (FM), mbiA_VZU2U(ut, (vz), (u)))

/* ============================================================
 * Section 5.  UB-safe overflow-checking integer arithmetic.
 *
 * Before using, #define mbiCfail to the action to take on overflow
 * (e.g. "goto fail" or "return (0)").  #undef mbiCfail at the end of
 * the function body.
 * ============================================================ */

/* internal helpers */
#define mbi__totypeof(templval, dstval) ((1 ? 0 : (templval)) + (dstval))
#define mbi__halftmax(stmax)                                                               \
    mbi__totypeof(stmax, (mbi__totypeof(stmax, 1) << (mbiMASK_BITS(stmax) / 2U)))
/* must constant-evaluate even when ut is signed */
#define mbi__halftype(ut)                                                                  \
    mbiOT(ut, mbiTYPE_ISU(ut), mbiOshl(ut, 1U, mbiTYPE_UBITS(ut) / 2U), 2)
#define mbi__uabovehalftype(ut, a, b)   (((ut)a | (ut)b) >= mbi__halftype(ut))
#define mbi__sabovehalftype(stmax, a, b)                                                   \
    (a < 0 ? 1 : (mbi__totypeof(stmax, a) | mbi__totypeof(stmax, b)) >= mbi__halftmax(stmax))

/* unsigned: check after the operation */
#define mbiCAUinc(vl)                   mbiCAUadd(vl, 1U)
#define mbiCAUdec(vl)                   mbiCAUsub(vl, 1U)
#define mbiCAUadd(vl, vr)                                                                  \
    do {                                                                                   \
        (vl) += mbiUI(vr);                                                                 \
        if (__predict_false(mbiUI(vl) < mbiUI(vr)))                                        \
            mbiCfail;                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCAUsub(vl, vr)                                                                  \
    do {                                                                                   \
        if (__predict_false(mbiUI(vl) < mbiUI(vr)))                                        \
            mbiCfail;                                                                      \
        (vl) -= mbiUI(vr);                                                                 \
    } while (/* CONSTCOND */ 0)
#define mbiCAUmul(ut, vl, vr)                                                              \
    do {                                                                                   \
        if (__predict_false((vr) != 0 && mbi__uabovehalftype(ut, (vl), (vr)) &&            \
                            mbiOU(ut, mbiTYPE_UMAX(ut), /, (ut)(vr)) < (ut)(vl)))          \
            mbiCfail;                                                                      \
        (vl) *= (vr);                                                                      \
    } while (/* CONSTCOND */ 0)

/* signed: lim is the prefix (e.g. SHRT, INT) */
#define mbiCASinc(lim, vl)                                                                 \
    do {                                                                                   \
        if (__predict_false((vl) == lim##_MAX))                                            \
            mbiCfail;                                                                      \
        ++(vl);                                                                            \
    } while (/* CONSTCOND */ 0)
#define mbiCASdec(lim, vl)                                                                 \
    do {                                                                                   \
        if (__predict_false((vl) == lim##_MIN))                                            \
            mbiCfail;                                                                      \
        --(vl);                                                                            \
    } while (/* CONSTCOND */ 0)
/* CAP* assumes vr is positive */
#define mbiCAPadd(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (__predict_false((vl) > (lim##_MAX - (vr))))                                    \
            mbiCfail;                                                                      \
        (vl) += (vr);                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCAPsub(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (__predict_false((vl) < (lim##_MIN + (vr))))                                    \
            mbiCfail;                                                                      \
        (vl) -= (vr);                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCAPmul(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (__predict_false((vr) != 0 && mbi__sabovehalftype(lim##_MAX, (vl), (vr)) &&     \
                            ((vl) < 0 ? (vl) < (lim##_MIN / (vr)) : (vl) > (lim##_MAX /    \
                                                                            (vr)))))       \
            mbiCfail;                                                                      \
        (vl) *= (vr);                                                                      \
    } while (/* CONSTCOND */ 0)
/* CAS* may have negative vr */
#define mbiCASadd(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (__predict_false((vr) < 0 ? (vl) < (lim##_MIN - (vr))                           \
                                     : (vl) > (lim##_MAX - (vr))))                         \
            mbiCfail;                                                                      \
        (vl) += (vr);                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCASsub(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (__predict_false((vr) < 0 ? (vl) > (lim##_MAX + (vr))                           \
                                     : (vl) < (lim##_MIN + (vr))))                         \
            mbiCfail;                                                                      \
        (vl) -= (vr);                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCASmul(lim, vl, vr)                                                             \
    do {                                                                                   \
        if (((vr) >= 0)                                                                    \
                ? __predict_false(                                                         \
                      (vr) != 0 && mbi__sabovehalftype(lim##_MAX, (vl), (vr)) &&           \
                      ((vl) < 0 ? (vl) < (lim##_MIN / (vr)) : (vl) > (lim##_MAX / (vr))))  \
                : /* vr < 0 */ __predict_false(                                            \
                      (vl) < 0 ? (vl) < (lim##_MAX / (vr))                                 \
                               : (vr) != -1 && (vl) > (lim##_MIN / (vr))))                 \
            mbiCfail;                                                                      \
        (vl) *= (vr);                                                                      \
    } while (/* CONSTCOND */ 0)

/* assignment with implementation-defined narrowing check */
#define mbiCAAlet(vl, srctype, vr)                                                         \
    do {                                                                                   \
        (vl) = (vr);                                                                       \
        if (__predict_false((srctype)(vl) != (srctype)(vr)))                               \
            mbiCfail;                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCASlet(dsttype, vl, srctype, vr)                                                \
    do {                                                                                   \
        (vl) = (dsttype)(vr);                                                              \
        if (__predict_false((srctype)(vl) != (srctype)(vr)))                               \
            mbiCfail;                                                                      \
    } while (/* CONSTCOND */ 0)

/* safe-to-use mbiA_U2S / mbiA_VZM2S for the given in-range value */
#if mbiSAFECOMPLEMENT
#define mbiCAsafeU2S(lim, ut, v)                                                           \
    do {                                                                                   \
        (void)(ut)(v);                                                                     \
        (void)(lim##_MAX);                                                                 \
    } while (/* CONSTCOND */ 0)
#define mbiCAsafeVZM2S(lim, ut, vz, m)                                                     \
    do {                                                                                   \
        (void)(ut)(m);                                                                     \
        (void)(lim##_MAX);                                                                 \
        (void)(vz);                                                                        \
    } while (/* CONSTCOND */ 0)
#else /* one's complement / sign-and-magnitude / -type_MAX-1 traps */
#define mbiCAsafeU2S(lim, ut, v)                                                           \
    do {                                                                                   \
        if (__predict_false((ut)(v) == mbiOU(ut, lim##_MAX, +, 1)))                        \
            mbiCfail;                                                                      \
    } while (/* CONSTCOND */ 0)
#define mbiCAsafeVZM2S(lim, ut, vz, m)                                                     \
    do {                                                                                   \
        if ((vz) && __predict_false((ut)(m) == mbiOU(ut, lim##_MAX, +, 1)))                \
            mbiCfail;                                                                      \
    } while (/* CONSTCOND */ 0)
#endif

/* ============================================================
 * Section 6.  Manual two's-complement K-arithmetic in unsigned vars.
 *
 * Add / sub / mul / bitwise / boolean / equality work directly on the
 * unsigned value.  Compare / shift / rotate / div / rem need K-helpers.
 * ============================================================ */

/* k-signed compare: < <= > >= */
#define mbiK_signbit(ut, HM)            mbiOU(ut, (HM), +, 1)
#define mbiK_signflip(ut, HM, v)        mbiOU(ut, (v), ^, mbiK_signbit(ut, (HM)))
#define mbiKcmp(ut, HM, vl, op, vr)                                                        \
    mbiCOU(ut, mbiK_signflip(ut, (HM), (vl)), op, mbiK_signflip(ut, (HM), (vr)))
#define mbiMKcmp(ut, FM, HM, vl, op, vr)                                                   \
    mbiKcmp(ut, (HM), mbiMM(ut, (FM), (vl)), op, mbiMM(ut, (FM), (vr)))

/* rotate / shift */
#define mbiKrol(ut, vl, vr)             mbiK_sr(ut, mbiK_rol, (vl), (vr), void)
#define mbiKror(ut, vl, vr)             mbiK_sr(ut, mbiK_ror, (vl), (vr), void)
#define mbiKshl(ut, vl, vr)             mbiK_sr(ut, mbiK_shl, (vl), (vr), void)
/* vz must be sgn(vl), e.g. via mbi{,M}A_U2VZ(ut,HM,vl) */
#define mbiKsar(ut, vz, vl, vr)         mbiK_sr(ut, mbiK_sar, (vl), (vr), (vz))
#define mbiKshr(ut, vl, vr)             mbiK_sr(ut, mbiK_shr, (vl), (vr), 0)
#define mbiMKrol(ut, FM, vl, vr)        mbiMK_sr(ut, (FM), mbiK_rol, (vl), (vr), void)
#define mbiMKror(ut, FM, vl, vr)        mbiMK_sr(ut, (FM), mbiK_ror, (vl), (vr), void)
#define mbiMKshl(ut, FM, vl, vr)        mbiMK_sr(ut, (FM), mbiK_shl, (vl), (vr), void)
#define mbiMKsar(ut, FM, vz, l, r)                                                         \
    mbiMOT(ut, (FM), (vz), mbiK_SR(ut, mbiMASK_BITS(FM), mbiMK_nr, (l), (r), (FM)),        \
           mbiK_SR(ut, mbiMASK_BITS(FM), mbiK_shr, (l), (r), 0))
#define mbiMKshr(ut, FM, vl, vr)        mbiMK_sr(ut, (FM), mbiK_shr, (vl), (vr), 0)
/* implementation */
#define mbiK_sr(ut, n, vl, vr, vz)      mbiK_SR(ut, mbiTYPE_UBITS(ut), n, vl, vr, vz)
#define mbiMK_sr(ut, FM, n, l, r, z)                                                       \
    mbiMM(ut, (FM), mbiK_SR(ut, mbiMASK_BITS(FM), n, mbiMM(ut, (FM), (l)), (r), (z)))
#define mbiK_SR(ut, b, n, l, r, vz)     mbiK_RS(ut, b, n, l, mbiUI(r) % mbiUI(b), (vz))
#define mbiK_RS(ut, b, n, v, cl, zx)    mbiOT(ut, cl, n(ut, v, cl, b - (cl), zx), v)
#define mbiK_shl(ut, ax, cl, CL, z)     mbiOshl(ut, ax, cl)
#define mbiK_shr(ut, ax, cl, CL, z)     mbiOshr(ut, ax, cl)
#define mbiK_sar(ut, ax, cl, CL, z)                                                        \
    mbiOT(ut, z, mbiOU1(ut, ~, mbiOshr(ut, mbiOU1(ut, ~, ax), cl)), mbiOshr(ut, ax, cl))
#define mbiMK_nr(ut, ax, cl, CL, m)                                                        \
    mbiOU1(ut, ~, mbiOshr(ut, mbiMO1(ut, m, ~, ax), cl))
#define mbiK_rol(ut, ax, cl, CL, z)     mbiOU(ut, mbiOshl(ut, ax, cl), |, mbiOshr(ut, ax, CL))
#define mbiK_ror(ut, ax, cl, CL, z)     mbiOU(ut, mbiOshr(ut, ax, cl), |, mbiOshl(ut, ax, CL))

/* k-signed division and remainder */
#define mbiKdiv(ut, HM, vl, vr)                                                            \
    mbiA_VZU2U(ut, mbiA_U2VZ(ut, (HM), (vl)) ^ mbiA_U2VZ(ut, (HM), (vr)),                  \
               mbiUI(mbiA_U2M(ut, (HM), (vl))) / mbiUI(mbiA_U2M(ut, (HM), (vr))))
#define mbiMK_div(ut, FM, HM, vl, vr)                                                      \
    mbiA_VZU2U(ut, mbiMA_U2VZ(ut, (FM), (HM), (vl)) ^ mbiMA_U2VZ(ut, (FM), (HM), (vr)),    \
               mbiUI(mbiMA_U2M(ut, (FM), (HM), (vl))) /                                    \
                   mbiUI(mbiMA_U2M(ut, (FM), (HM), (vr))))
#define mbiMKdiv(ut, FM, HM, vl, vr)    mbiMM(ut, (FM), mbiMK_div(ut, (FM), (HM), (vl), (vr)))
#define mbiK_rem(ut, vl, vr, vdiv)      mbiOU(ut, vl, -, mbiOU(ut, vdiv, *, vr))
#define mbiKrem(ut, HM, vl, vr)                                                            \
    mbiK_rem(ut, (vl), (vr), mbiKdiv(ut, (HM), (vl), (vr)))
#define mbiMKrem(ut, FM, HM, vl, vr)                                                       \
    mbiMM(ut, (FM), mbiK_rem(ut, (vl), (vr), mbiMK_div(ut, (FM), (HM), (vl), (vr))))
/* statement form, assigning to dstdiv and dstrem */
#define mbiKdivrem(dstdiv, dstrem, ut, HM, vl, vr)                                         \
    do {                                                                                   \
        ut mbi__TMP = mbiKdiv(ut, (HM), (vl), (vr));                                       \
        (dstdiv) = mbi__TMP;                                                               \
        (dstrem) = mbiK_rem(ut, (vl), (vr), mbi__TMP);                                     \
    } while (/* CONSTCOND */ 0)
#define mbiMKdivrem(dstdiv, dstrem, ut, FM, HM, vl, vr)                                    \
    do {                                                                                   \
        ut mbi__TMP = mbiMK_div(ut, (FM), (HM), (vl), (vr));                               \
        (dstdiv) = mbiMM(ut, (FM), mbi__TMP);                                              \
        (dstrem) = mbiMM(ut, (FM), mbiK_rem(ut, (vl), (vr), mbi__TMP));                    \
    } while (/* CONSTCOND */ 0)

#endif /* !SYSKERN_MBSDINT_H */
