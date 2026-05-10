/*
 * compat.h — Compatibility shims for FreeBSD and QNX libc sources.
 *
 * Included via -include compat.h in the Makefile so that every
 * translation unit picks up the definitions automatically.
 */
#ifndef _QRV_LIBC_COMPAT_H
#define _QRV_LIBC_COMPAT_H

#include <sys/cdefs.h>

/* --- Always 64-bit file offsets and large-file aliases --- */
#define _FILE_OFFSET_BITS 64
#define _LARGEFILE64_SOURCE 1

/* --- QNX weak alias macro (no-op for static linking) --- */
#define LIBC_WEAK(a, b)

/* --- BSD typedefs used by FreeBSD string/stdlib sources --- */
typedef unsigned char  u_char;
typedef unsigned short u_short;
typedef unsigned int   u_int;
typedef unsigned long  u_long;

/* --- LONG_BIT: not guaranteed by standard <limits.h> --- */
#include <limits.h>
#ifndef LONG_BIT
#if __LP64__
#define LONG_BIT 64
#else
#define LONG_BIT 32
#endif
#endif

#endif /* _QRV_LIBC_COMPAT_H */
