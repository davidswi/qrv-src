/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1990, 1993
 *  The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Chris Torek.
 *
 * Adapted for QRV-OS by Yuri Zaporozhets.
 */

#ifndef _STDIO_H_
#define _STDIO_H_

#include <sys/cdefs.h>
#include <stddef.h>
#include <sys/_offsettypes.h>
#include <sys/_sizetypes.h>

#ifndef _VA_LIST_DECLARED
#include <stdarg.h>
#define _VA_LIST_DECLARED
#endif

#define _FSTDIO

/* stdio buffers */
struct __sbuf {
    unsigned char *_base;
    int _size;
};

/*
 * stdio state variables.
 *
 * The following always hold:
 *
 *  if (_flags&(__SLBF|__SWR)) == (__SLBF|__SWR),
 *      _lbfsize is -_bf._size, else _lbfsize is 0
 *  if _flags&__SRD, _w is 0
 *  if _flags&__SWR, _r is 0
 */
struct __sFILE {
    unsigned char *_p;      /* current position in (some) buffer */
    int _r;                 /* read space left for getc() */
    int _w;                 /* write space left for putc() */
    unsigned short _flags;  /* flags, below; this FILE is free if 0 */
    short _file;            /* fileno, if Unix descriptor, else -1 */
    struct __sbuf _bf;      /* the buffer (at least 1 byte, if !NULL) */
    int _lbfsize;           /* 0 or -_bf._size, for inline putc */

    /* operations */
    void *_cookie;          /* cookie passed to io functions */
    int (*_close)(void *);
    int (*_read)(void *, char *, int);
    fpos_t (*_seek)(void *, fpos_t, int);
    int (*_write)(void *, const char *, int);

    /* separate buffer for long sequences of ungetc() */
    struct __sbuf _ub;      /* ungetc buffer */
    unsigned char *_up;     /* saved _p when _p is doing ungetc data */
    int _ur;                /* saved _r when _r is counting ungetc data */

    /* tricks to meet minimum requirements even when malloc() fails */
    unsigned char _ubuf[3]; /* guarantee an ungetc() buffer */
    unsigned char _nbuf[1]; /* guarantee a getc() buffer */

    /* separate buffer for fgetln() when line crosses buffer boundary */
    struct __sbuf _lb;      /* buffer for fgetln() */

    /* Unix stdio files get aligned to block boundaries on fseek() */
    int _blksize;           /* stat.st_blksize (may be != _bf._size) */
    fpos_t _offset;         /* current lseek offset */

    /* Threading fields — reserved for ABI compat, unused in QRV */
    void *_fl_mutex;
    void *_fl_owner;
    int _fl_count;
    int _orientation;
    int _flags2;
};

#ifndef _STDFILE_DECLARED
#define _STDFILE_DECLARED
typedef struct __sFILE FILE;
#endif

#ifndef _STDSTREAM_DECLARED
__BEGIN_DECLS
extern FILE *__stdinp;
extern FILE *__stdoutp;
extern FILE *__stderrp;
__END_DECLS
#define _STDSTREAM_DECLARED
#endif

#define __SLBF  0x0001      /* line buffered */
#define __SNBF  0x0002      /* unbuffered */
#define __SRD   0x0004      /* OK to read */
#define __SWR   0x0008      /* OK to write */
    /* RD and WR are never simultaneously asserted */
#define __SRW   0x0010      /* open for reading & writing */
#define __SEOF  0x0020      /* found EOF */
#define __SERR  0x0040      /* found error */
#define __SMBF  0x0080      /* _bf._base is from malloc */
#define __SAPP  0x0100      /* fdopen()ed in append mode */
#define __SSTR  0x0200      /* this is an sprintf/snprintf string */
#define __SOPT  0x0400      /* do fseek() optimization */
#define __SNPT  0x0800      /* do not do fseek() optimization */
#define __SOFF  0x1000      /* set iff _offset is in fact correct */
#define __SMOD  0x2000      /* true => fgetln modified _p text */
#define __SALC  0x4000      /* allocate string space dynamically */
#define __SIGN  0x8000      /* ignore this file in _fwalk */

/* Helper for clearing flags without sign-conversion warnings */
#define __sclear(fp, flags)  ((fp)->_flags &= (unsigned short)~(unsigned)(flags))

#define __S2OAP 0x0001      /* O_APPEND mode is set */

#define _IOFBF  0           /* setvbuf should set fully buffered */
#define _IOLBF  1           /* setvbuf should set line buffered */
#define _IONBF  2           /* setvbuf should set unbuffered */

#define BUFSIZ  1024        /* size of buffer used by setbuf */
#define EOF     (-1)

#ifndef FOPEN_MAX
#define FOPEN_MAX   20      /* must be <= OPEN_MAX */
#endif
#define FILENAME_MAX 1024

#ifndef SEEK_SET
#define SEEK_SET    0
#endif
#ifndef SEEK_CUR
#define SEEK_CUR    1
#endif
#ifndef SEEK_END
#define SEEK_END    2
#endif

#define stdin   __stdinp
#define stdout  __stdoutp
#define stderr  __stderrp

__BEGIN_DECLS

/* ANSI C functions */
void     clearerr(FILE *);
int      fclose(FILE *);
int      feof(FILE *);
int      ferror(FILE *);
int      fflush(FILE *);
int      fgetc(FILE *);
char    *fgets(char *__restrict, int, FILE *__restrict);
FILE    *fopen(const char *__restrict, const char *__restrict);
int      fprintf(FILE *__restrict, const char *__restrict, ...)
             __printflike(2, 3);
int      fputc(int, FILE *);
int      fputs(const char *__restrict, FILE *__restrict);
size_t   fread(void *__restrict, size_t, size_t, FILE *__restrict);
int      fseek(FILE *, long, int);
long     ftell(FILE *);
size_t   fwrite(const void *__restrict, size_t, size_t, FILE *__restrict);
int      getc(FILE *);
int      getchar(void);
void     perror(const char *);
int      printf(const char *__restrict, ...) __printflike(1, 2);
int      putc(int, FILE *);
int      putchar(int);
int      puts(const char *);
void     rewind(FILE *);
void     setbuf(FILE *__restrict, char *__restrict);
int      setvbuf(FILE *__restrict, char *__restrict, int, size_t);
int      sprintf(char *__restrict, const char *__restrict, ...)
             __printflike(2, 3);
int      ungetc(int, FILE *);
int      vfprintf(FILE *__restrict, const char *__restrict, va_list)
             __printflike(2, 0);
int      vprintf(const char *__restrict, va_list) __printflike(1, 0);
int      vsprintf(char *__restrict, const char *__restrict, va_list)
             __printflike(2, 0);
int      snprintf(char *__restrict, size_t, const char *__restrict, ...)
             __printflike(3, 4);
int      vsnprintf(char *__restrict, size_t, const char *__restrict,
             va_list) __printflike(3, 0);

/* POSIX */
FILE    *fdopen(int, const char *);
int      fileno(FILE *);
int      fseeko(FILE *, off_t, int);
off_t    ftello(FILE *);

/* BSD extensions */
int      asprintf(char **, const char *, ...) __printflike(2, 3);
int      vasprintf(char **, const char *, va_list) __printflike(2, 0);
char    *fgetln(FILE *, size_t *);
FILE    *funopen(const void *,
             int (*)(void *, char *, int),
             int (*)(void *, const char *, int),
             fpos_t (*)(void *, fpos_t, int),
             int (*)(void *));
#define fropen(cookie, fn)  funopen(cookie, fn, 0, 0, 0)
#define fwopen(cookie, fn)  funopen(cookie, 0, fn, 0, 0)

/* Internal functions used by macros */
int     __srget(FILE *);
int     __swbuf(int, FILE *);

/*
 * Inline/macro versions of getc/putc for performance.
 */
#define __sgetc(p)  (--(p)->_r < 0 ? __srget(p) : (int)(*(p)->_p++))

static __inline int __sputc(int _c, FILE *_p)
{
    if (--_p->_w >= 0 || (_p->_w >= _p->_lbfsize && (char)_c != '\n'))
        return (*_p->_p++ = (unsigned char)_c);
    else
        return (__swbuf(_c, _p));
}

extern int __isthreaded;

#ifndef __cplusplus

#define __sfeof(p)      (((p)->_flags & __SEOF) != 0)
#define __sferror(p)    (((p)->_flags & __SERR) != 0)
#define __sclearerr(p)  ((void)(__sclear((p), __SERR|__SEOF)))
#define __sfileno(p)    ((p)->_file)

#define feof(p)     __sfeof(p)
#define ferror(p)   __sferror(p)
#define clearerr(p) __sclearerr(p)

#define getc(fp)    __sgetc(fp)
#define putc(x, fp) __sputc(x, fp)

#define getchar()   getc(stdin)
#define putchar(x)  putc(x, stdout)

#endif /* __cplusplus */

__END_DECLS

#endif /* !_STDIO_H_ */
