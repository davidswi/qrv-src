/*
 * sys/features.h — Feature test macros and POSIX visibility controls
 *
 * Derived from newlib/FreeBSD. Stripped of RTEMS, Cygwin, XMK, SVR4.
 * QRV-OS only targets GCC >= 10 on LP64 (RISC-V, x86_64).
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _SYS_FEATURES_H
#define _SYS_FEATURES_H

/* Macro to test version of GCC.  Returns 0 for non-GCC or too old GCC. */
#ifndef __GNUC_PREREQ
# if defined __GNUC__ && defined __GNUC_MINOR__
#  define __GNUC_PREREQ(maj, min) \
    ((__GNUC__ << 16) + __GNUC_MINOR__ >= ((maj) << 16) + (min))
# else
#  define __GNUC_PREREQ(maj, min) 0
# endif
#endif
/* BSD-style variant with trailing underscores */
#define __GNUC_PREREQ__(ma, mi) __GNUC_PREREQ(ma, mi)


/*
 * Feature test macros control which symbols are exposed by system headers.
 * Any of these must be defined before including any headers.
 *
 * _GNU_SOURCE          All POSIX + GNU extensions
 * _POSIX_C_SOURCE      POSIX version (e.g. 200809L)
 * _XOPEN_SOURCE        XSI version (e.g. 700)
 * _DEFAULT_SOURCE      POSIX-2008 + BSD + SVr4 (default if nothing set)
 * _ISOC11_SOURCE       ISO C11
 */

#ifdef _GNU_SOURCE
#undef _ATFILE_SOURCE
#define _ATFILE_SOURCE      1
#undef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE     1
#undef _ISOC99_SOURCE
#define _ISOC99_SOURCE      1
#undef _ISOC11_SOURCE
#define _ISOC11_SOURCE      1
#undef _POSIX_SOURCE
#define _POSIX_SOURCE       1
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE     200809L
#undef _XOPEN_SOURCE
#define _XOPEN_SOURCE       700
#undef _XOPEN_SOURCE_EXTENDED
#define _XOPEN_SOURCE_EXTENDED 1
#endif

#if defined(_BSD_SOURCE) || defined(_SVID_SOURCE) || \
   (!defined(__STRICT_ANSI__) && !defined(_ANSI_SOURCE) && \
   !defined(_ISOC99_SOURCE) && !defined(_POSIX_SOURCE) && \
   !defined(_POSIX_C_SOURCE) && !defined(_XOPEN_SOURCE))
#undef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE     1
#endif

#if defined(_DEFAULT_SOURCE)
#undef _POSIX_SOURCE
#define _POSIX_SOURCE       1
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE     200809L
#endif

#if !defined(_POSIX_SOURCE) && !defined(_POSIX_C_SOURCE) && \
  ((!defined(__STRICT_ANSI__) && !defined(_ANSI_SOURCE)) || \
   (_XOPEN_SOURCE - 0) >= 500)
#define _POSIX_SOURCE       1
#if !defined(_XOPEN_SOURCE) || (_XOPEN_SOURCE - 0) >= 700
#define _POSIX_C_SOURCE     200809L
#elif (_XOPEN_SOURCE - 0) >= 600
#define _POSIX_C_SOURCE     200112L
#elif (_XOPEN_SOURCE - 0) >= 500
#define _POSIX_C_SOURCE     199506L
#elif (_XOPEN_SOURCE - 0) < 500
#define _POSIX_C_SOURCE     2
#endif
#endif

#if defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809
#undef _ATFILE_SOURCE
#define _ATFILE_SOURCE      1
#endif

/*
 * Internal visibility macros — used by system headers, never by applications.
 */

#ifdef _ATFILE_SOURCE
#define __ATFILE_VISIBLE    1
#else
#define __ATFILE_VISIBLE    0
#endif

#ifdef _DEFAULT_SOURCE
#define __BSD_VISIBLE       1
#define __SVID_VISIBLE      1
#define __MISC_VISIBLE      1
#else
#define __BSD_VISIBLE       0
#define __SVID_VISIBLE      0
#define __MISC_VISIBLE      0
#endif

#ifdef _GNU_SOURCE
#define __GNU_VISIBLE       1
#else
#define __GNU_VISIBLE       0
#endif

#if defined(_ISOC11_SOURCE) || \
  (__STDC_VERSION__ - 0) >= 201112L || (__cplusplus - 0) >= 201103L
#define __ISO_C_VISIBLE     2011
#elif defined(_ISOC99_SOURCE) || (_POSIX_C_SOURCE - 0) >= 200112L || \
  (__STDC_VERSION__ - 0) >= 199901L || defined(__cplusplus)
#define __ISO_C_VISIBLE     1999
#else
#define __ISO_C_VISIBLE     1990
#endif

#if defined(_LARGEFILE_SOURCE) || (_XOPEN_SOURCE - 0) >= 500
#define __LARGEFILE_VISIBLE 1
#else
#define __LARGEFILE_VISIBLE 0
#endif

#if (_POSIX_C_SOURCE - 0) >= 200809L
#define __POSIX_VISIBLE     200809
#elif (_POSIX_C_SOURCE - 0) >= 200112L
#define __POSIX_VISIBLE     200112
#elif (_POSIX_C_SOURCE - 0) >= 199506L
#define __POSIX_VISIBLE     199506
#elif (_POSIX_C_SOURCE - 0) >= 199309L
#define __POSIX_VISIBLE     199309
#elif (_POSIX_C_SOURCE - 0) >= 2 || defined(_XOPEN_SOURCE)
#define __POSIX_VISIBLE     199209
#elif defined(_POSIX_SOURCE) || defined(_POSIX_C_SOURCE)
#define __POSIX_VISIBLE     199009
#else
#define __POSIX_VISIBLE     0
#endif

#if (_XOPEN_SOURCE - 0) >= 700
#define __XSI_VISIBLE       700
#elif (_XOPEN_SOURCE - 0) >= 600
#define __XSI_VISIBLE       600
#elif (_XOPEN_SOURCE - 0) >= 500
#define __XSI_VISIBLE       500
#elif defined(_XOPEN_SOURCE) && defined(_XOPEN_SOURCE_EXTENDED)
#define __XSI_VISIBLE       4
#elif defined(_XOPEN_SOURCE)
#define __XSI_VISIBLE       1
#else
#define __XSI_VISIBLE       0
#endif

#if _FORTIFY_SOURCE > 0 && !defined(__cplusplus) && !defined(__lint__) && \
   (__OPTIMIZE__ > 0 || defined(__clang__)) && __GNUC_PREREQ__(4, 1)
#  if _FORTIFY_SOURCE > 1
#    define __SSP_FORTIFY_LEVEL 2
#  else
#    define __SSP_FORTIFY_LEVEL 1
#  endif
#else
#  define __SSP_FORTIFY_LEVEL 0
#endif

#endif /* _SYS_FEATURES_H */
