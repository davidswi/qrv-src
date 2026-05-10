/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1983 Regents of the University of California.
 * All rights reserved.
 *
 * This is a very fast storage allocator.  It allocates blocks of a small
 * number of different sizes, and keeps free lists of each size.  Blocks
 * that don't exactly fit are passed up to the next larger size.
 *
 * Adapted for QRV-OS: backing store uses a static arena instead of
 * mmap, suitable for freestanding / kernel-mode use.  User-mode programs
 * can override morepages() later to use QRV mmap.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "rtld_malloc.h"

/* --- Backing store: static arena ------------------------------------- */

#define QRV_MALLOC_ARENA_SIZE   (512 * 1024)   /* 512 KiB bootstrap heap */
#define QRV_PAGE_SIZE           4096

static char   arena[QRV_MALLOC_ARENA_SIZE]
    __attribute__((aligned(QRV_PAGE_SIZE)));
static char  *pagepool_start = arena;
static char  *pagepool_end   = arena + QRV_MALLOC_ARENA_SIZE;

static int    pagesz;

/* --- Overhead per allocated block ------------------------------------ */

union overhead {
    union overhead *ov_next;        /* when free */
    struct {
        uint16_t ovu_index;         /* bucket # */
        uint8_t  ovu_magic;         /* magic number */
    } ovu;
#define ov_magic  ovu.ovu_magic
#define ov_index  ovu.ovu_index
};

#define MAGIC           0xef
#define AMAGIC          0xdf

/* --- Free lists ------------------------------------------------------ */

#define LOW_BITS            3
#define FIRST_BUCKET_SIZE   (1U << LOW_BITS)
#define NBUCKETS            30

static union overhead *nextf[NBUCKETS];

/* --- SMP lock -------------------------------------------------------- */
/*
 * The allocator's free lists are global.  On SMP, multiple taskman pool
 * threads call malloc/free concurrently.  Without a lock, two CPUs can
 * pop the same block from nextf[], returning the same pointer twice.
 *
 * Simple test-and-set spinlock with interrupt disable — this allocator
 * is only called from S-mode thread context, never from interrupts.
 */
static volatile unsigned alloc_slock;

static inline void alloc_lock(void)
{
    while (__sync_lock_test_and_set(&alloc_slock, 1))
        ;
}

static inline void alloc_unlock(void)
{
    __sync_lock_release(&alloc_slock);
}

/* --- Helpers --------------------------------------------------------- */

#define roundup2(x, y)   (((x) + ((y) - 1)) & ~((uintptr_t)(y) - 1))

static void *cp2op(void *cp)
{
    return (char *)cp - sizeof(union overhead);
}

static void  morecore(int bucket);

/* --- morepages: grow the page pool from the static arena ------------- */
/* Returns number of pages obtained, 0 on failure.                       */

static int morepages(int n)
{
    /*
     * Static arena — we just carve pages from the end.
     * Once exhausted, there's nothing left.
     */
    size_t need = (size_t)n * QRV_PAGE_SIZE;
    char *aligned = (char *)roundup2((uintptr_t)pagepool_start,
                                     QRV_PAGE_SIZE);

    if ((size_t)(pagepool_end - aligned) < need)
        return 0;

    pagepool_start = aligned;
    pagepool_end   = aligned + need;
    /* Actually we keep pagepool_end where it was — just advance start */
    pagepool_start = aligned;
    pagepool_end   = arena + QRV_MALLOC_ARENA_SIZE;
    /* But caller only uses [pagepool_start .. pagepool_start + need) */
    return n;
}

/* --- Core allocator (from FreeBSD rtld_malloc.c) --------------------- */

void *__crt_malloc(size_t nbytes)
{
    union overhead *op;
    int bucket;
    size_t amt;
    void *ret;

    if (pagesz == 0)
        pagesz = QRV_PAGE_SIZE;

    amt = FIRST_BUCKET_SIZE;
    bucket = 0;
    while (nbytes > amt - sizeof(*op)) {
        amt <<= 1;
        bucket++;
        if (amt == 0 || bucket >= NBUCKETS)
            return NULL;
    }

    alloc_lock();
    if ((op = nextf[bucket]) == NULL) {
        morecore(bucket);
        if ((op = nextf[bucket]) == NULL) {
            alloc_unlock();
            return NULL;
        }
    }
    nextf[bucket] = op->ov_next;
    op->ov_magic = MAGIC;
    op->ov_index = (uint16_t)bucket;
    ret = (char *)(op + 1);
    alloc_unlock();
    return ret;
}

void *__crt_calloc(size_t num, size_t size)
{
    void *ret;

    if (size != 0 && (num * size) / size != num)
        return NULL;            /* overflow */

    if ((ret = __crt_malloc(num * size)) != NULL)
        memset(ret, 0, num * size);
    return ret;
}

void *__crt_aligned_alloc_offset(size_t align, size_t size, size_t offset)
{
    void *mem;
    union overhead ov1;
    uintptr_t x;

    if (align < FIRST_BUCKET_SIZE)
        align = FIRST_BUCKET_SIZE;
    offset &= align - 1;
    mem = __crt_malloc(size + align + offset + sizeof(union overhead));
    if (mem == NULL)
        return NULL;
    x = roundup2((uintptr_t)mem + sizeof(union overhead), align);
    x += offset;
    ov1.ov_magic = AMAGIC;
    ov1.ov_index = (uint16_t)(x - (uintptr_t)mem + sizeof(union overhead));
    memcpy(cp2op((void *)x), &ov1, sizeof(ov1));
    return (void *)x;
}

static void morecore(int bucket)
{
    union overhead *op;
    int sz, amt, nblks;

    sz = (int)(FIRST_BUCKET_SIZE << bucket);
    if (sz < pagesz) {
        amt = pagesz;
        nblks = amt / sz;
    } else {
        amt = sz;
        nblks = 1;
    }
    if (amt > pagepool_end - pagepool_start)
        if (morepages(amt / pagesz + (128 * 1024 / pagesz)) == 0 &&
            morepages(amt / pagesz) == 0)
            return;

    op = (union overhead *)pagepool_start;
    pagepool_start += amt;

    nextf[bucket] = op;
    while (--nblks > 0) {
        op->ov_next = (union overhead *)((char *)op + sz);
        op = (union overhead *)((char *)op + sz);
    }
    op->ov_next = NULL;
}

void __crt_free(void *cp)
{
    union overhead *op, op1;
    void *opx;
    int size;

    if (cp == NULL)
        return;
    opx = cp2op(cp);
    memcpy(&op1, opx, sizeof(op1));
    op = (op1.ov_magic == AMAGIC)
        ? (void *)((char *)cp - op1.ov_index)
        : opx;
    if (op->ov_magic != MAGIC)
        return;                 /* sanity */
    size = op->ov_index;
    alloc_lock();
    op->ov_next = nextf[size];
    nextf[size] = op;
    alloc_unlock();
}

void *__crt_realloc(void *cp, size_t nbytes)
{
    size_t onb;
    int i;
    union overhead *op;
    char *res;

    if (cp == NULL)
        return __crt_malloc(nbytes);
    op = cp2op(cp);
    if (op->ov_magic != MAGIC)
        return NULL;
    i = op->ov_index;
    onb = (size_t)1 << (i + 3);
    if (onb < (size_t)pagesz)
        onb -= sizeof(*op);
    else
        onb += (size_t)pagesz - sizeof(*op);
    /* avoid the copy if same size block */
    if (i != 0) {
        size_t lower = (size_t)1 << (i + 2);
        if (lower < (size_t)pagesz)
            lower -= sizeof(*op);
        else
            lower += (size_t)pagesz - sizeof(*op);
        if (nbytes <= onb && nbytes > lower)
            return cp;
    } else {
        if (nbytes <= onb)
            return cp;
    }
    if ((res = __crt_malloc(nbytes)) == NULL)
        return NULL;
    memcpy(res, cp, (nbytes < onb) ? nbytes : onb);
    __crt_free(cp);
    return res;
}
