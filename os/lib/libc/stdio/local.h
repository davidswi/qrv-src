/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1990, 1993
 *  The Regents of the University of California.  All rights reserved.
 *
 * Adapted for QRV-OS: removed threading, wchar, locale dependencies.
 */

#ifndef _STDIO_LOCAL_H
#define _STDIO_LOCAL_H

#include <sys/types.h>
#include <string.h>
#include <stdlib.h>

/*
 * Information local to this implementation of stdio,
 * in particular, macros and private variables.
 */

extern int      _sread(FILE *, char *, int);
extern int      _swrite(FILE *, char const *, int);
extern fpos_t   _sseek(FILE *, fpos_t, int);
extern int      __sflush(FILE *);
extern int      __fflush(FILE *fp);
extern FILE    *__sfp(void);
extern int      __slbexpand(FILE *, size_t);
extern int      __srefill(FILE *);
extern int      __sread(void *, char *, int);
extern int      __swrite(void *, char const *, int);
extern fpos_t   __sseek(void *, fpos_t, int);
extern int      __sclose(void *);
extern void     __sinit(void);
extern void     _cleanup(void);
extern void     __smakebuf(FILE *);
extern unsigned __swhatbuf(FILE *, size_t *, int *);
extern int      _fwalk(int (*)(FILE *));
extern int      __swsetup(FILE *);
extern int      __sflags(const char *, int *);
extern int      __ungetc(int, FILE *);
extern int      __vfprintf(FILE *, const char *, va_list);
extern size_t   __fread(void *__restrict buf, size_t size, size_t count,
                FILE *__restrict fp);
extern int      __sdidinit;

/*
 * Prepare the given FILE for writing, and return 0 iff it
 * can be written now.  Otherwise, return EOF and set errno.
 */
#define prepwrite(fp) \
    ((((fp)->_flags & __SWR) == 0 || \
        ((fp)->_bf._base == NULL && ((fp)->_flags & __SSTR) == 0)) && \
     __swsetup(fp))

/*
 * Test whether the given stdio file has an active ungetc buffer;
 * release such a buffer, without restoring ordinary unread data.
 */
#define HASUB(fp) ((fp)->_ub._base != NULL)
#define FREEUB(fp) { \
    if ((fp)->_ub._base != (fp)->_ubuf) \
        free((char *)(fp)->_ub._base); \
    (fp)->_ub._base = NULL; \
}

/*
 * test for an fgetln() buffer.
 */
#define HASLB(fp) ((fp)->_lb._base != NULL)
#define FREELB(fp) { \
    free((char *)(fp)->_lb._base); \
    (fp)->_lb._base = NULL; \
}

/*
 * Structure initializations for 'fake' FILE objects.
 */
#define FAKE_FILE { \
    ._file = -1, \
}

/* No-op orientation (no wide-char support) */
#define ORIENT(fp, o) ((void)0)

/* No threading — FLOCKFILE/FUNLOCKFILE are no-ops */
#define FLOCKFILE(fp)   ((void)0)
#define FUNLOCKFILE(fp) ((void)0)

#endif /* _STDIO_LOCAL_H */
