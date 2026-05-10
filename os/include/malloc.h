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
 *  malloc.h	Memory allocation functions
 *

 */
#ifndef _MALLOC_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#if !defined(__cplusplus) || defined(_STD_USING) || defined(_GLOBAL_USING)
#define _MALLOC_H_INCLUDED
#endif

#ifndef _MALLOC_H_DECLARED
#define _MALLOC_H_DECLARED

#if defined(__EXT_QNX) && !defined(_alloca)
#ifndef _ALLOCA_H_INCLUDED
#include <alloca.h>
#endif
#endif
__BEGIN_DECLS
extern void *calloc(size_t __n, size_t __size);
extern void *malloc(size_t __size);
extern void *realloc(void *__ptr, size_t __size);
extern void free(void *__ptr);

#if defined(__EXT_POSIX1_200112)    /* Approved 1003.1d D14 */
extern int posix_memalign(void **__memptr, size_t __alignment, size_t __size);
#endif

#if defined(__EXT_XOPEN_EX)
extern void *valloc(size_t __size);
#endif

#if defined(__EXT_QNX)
extern int cfree(void *__ptr);
extern void *_scalloc(size_t __size);
extern void *_smalloc(size_t __size);
extern void *_srealloc(void *__ptr, size_t __old_size, size_t __new_size);
extern void _sfree(void *__ptr, size_t __size);
#endif

#if defined(__EXT_QNX)          /* SVID/XPG/ELIX functions */
/* This shouldn't really be an enum for C++ compatibility */
enum malloc_opt_cmds {
    MALLOC_VERIFY,
    MALLOC_VERIFY_ON,
    MALLOC_STATS,
    MALLOC_FREE_CHECK,
    MALLOC_ARENA_SIZE,
    MALLOC_MONOTONIC_GROWTH,
    MALLOC_MEMORY_HOLD,
    MALLOC_ARENA_CACHE_MAXSZ,
    MALLOC_ARENA_CACHE_MAXBLK,
    MALLOC_ARENA_CACHE_FREE_NOW,
    MALLOC_LAST,

    M_MXFAST = MALLOC_LAST,
    M_NLBLKS,
    M_GRAIN,
    M_TRIM_THRESHOLD,
    M_TOP_PAD,
    M_MMAP_THRESHOLD,
    M_MMAP_MAX
};

struct malloc_stats {
    unsigned m_small_freemem;   /* memory in free small blocks */
    unsigned m_freemem;         /* memory in free big blocks */
    unsigned m_small_overhead;  /* space in header block headers */
    unsigned m_overhead;        /* space used by block headers */
    unsigned m_small_allocmem;  /* space in small blocks in use */
    unsigned m_allocmem;        /* space in big blocks in use */
    unsigned m_coreallocs;      /* number of core allocations performed */
    unsigned m_corefrees;       /* number of core de-allocations performed */
    unsigned m_heapsize;        /* size of the arena */
    unsigned m_frees;           /* number of frees performed */
    unsigned m_allocs;          /* number of allocations performed */
    unsigned m_reallocs;        /* number of realloc functions performed */
    unsigned m_small_blocks;    /* number of small blocks */
    unsigned m_blocks;          /* number of big blocks */
    unsigned m_hblocks;         /* number of header blocks */
};

struct mallinfo {
    int arena;                  /* size of the arena */
    int ordblks;                /* number of big blocks in use */
    int smblks;                 /* number of small blocks in use */
    int hblks;                  /* number of header blocks in use */
    int hblkhd;                 /* space in header block headers */
    int usmblks;                /* space in small blocks in use */
    int fsmblks;                /* memory in free small blocks */
    int uordblks;               /* space in big blocks in use */
    int fordblks;               /* memory in free big blocks */
    int keepcost;               /* penalty if M_KEEP is used -- not used */
};

enum mcheck_status {
    MCHECK_DISABLED = -1, MCHECK_OK = 0, MCHECK_HEAD, MCHECK_TAIL, MCHECK_FREE
};

extern struct mallinfo mallinfo(void);
extern int mallopt(int __cmd, int __value);
extern enum mcheck_status mprobe(void *__ptr);
extern int mcheck(void (*__abort_fn)(enum mcheck_status __status));

extern void *memalign(size_t __alignment, size_t __size);
#endif
__END_DECLS
#endif
#ifdef _STD_USING
using std::malloc;
using std::calloc;
using std::free;
using std::realloc;
#endif                          /* _STD_USING */

#endif
