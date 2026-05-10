/*
 * bio.c — block I/O layer for fs-qrv
 *
 * Reads/writes blocks via pread()/pwrite() on the block device fd.
 * Simple LRU buffer cache (static array, no malloc).
 *
 * devb-virtio reads at most 512 bytes per call, so we loop to fill
 * a 4K block.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#include "bio.h"

#define NBUF 32
#define SECTOR_SIZE 512

static int blkfd = -1;
static struct buf bcache[NBUF];
static uint32_t tick;

int bio_init(const char *devpath)
{
    /*
     * Open read-only — fs-qrv is read-only for now, and block-device
     * resmgrs (devb-nvme today) reject anything other than O_RDONLY
     * with EROFS before iofunc_open_default even runs.
     */
    blkfd = open(devpath, O_RDONLY);
    if (blkfd < 0)
        return -1;
    memset(bcache, 0, sizeof(bcache));
    tick = 0;
    return 0;
}

/*
 * Read a full block from the device.
 * devb-virtio only handles 512 bytes per read, so we loop.
 * Uses lseek+read since pread may not be in libc yet.
 */
static int dev_read(uint64_t blockno, uint8_t *buf)
{
    off_t off = (off_t)(blockno * QRVFS_BSIZE);
    if (lseek(blkfd, off, SEEK_SET) < 0)
        return -1;

    size_t remain = QRVFS_BSIZE;
    uint8_t *p = buf;
    while (remain > 0) {
        ssize_t n = read(blkfd, p, SECTOR_SIZE);
        if (n <= 0)
            return -1;
        p += n;
        remain -= (size_t)n;
    }
    return 0;
}

/*
 * Write a full block to the device (sector-at-a-time).
 */
static int dev_write(uint64_t blockno, const uint8_t *buf)
{
    off_t off = (off_t)(blockno * QRVFS_BSIZE);
    if (lseek(blkfd, off, SEEK_SET) < 0)
        return -1;

    size_t remain = QRVFS_BSIZE;
    const uint8_t *p = buf;
    while (remain > 0) {
        ssize_t n = write(blkfd, p, SECTOR_SIZE);
        if (n <= 0)
            return -1;
        p += n;
        remain -= (size_t)n;
    }
    return 0;
}

/*
 * Find or evict a buffer cache entry.
 */
static struct buf *bget(uint64_t blockno)
{
    /* Look for cached entry */
    for (int i = 0; i < NBUF; i++) {
        if (bcache[i].valid && bcache[i].blockno == blockno) {
            bcache[i].refcnt++;
            bcache[i].lru_tick = ++tick;
            return &bcache[i];
        }
    }

    /* Find free or LRU entry */
    struct buf *victim = NULL;
    uint32_t oldest = ~0u;
    for (int i = 0; i < NBUF; i++) {
        if (bcache[i].refcnt == 0 && bcache[i].lru_tick < oldest) {
            oldest = bcache[i].lru_tick;
            victim = &bcache[i];
        }
    }

    if (!victim) {
        /* All buffers in use — should not happen with proper usage */
        fprintf(stderr, "fs-qrv: bio: no free buffers\n");
        return NULL;
    }

    /* Write back dirty victim */
    if (victim->valid && victim->dirty) {
        dev_write(victim->blockno, victim->data);
        victim->dirty = 0;
    }

    victim->blockno = blockno;
    victim->valid = 0;
    victim->dirty = 0;
    victim->refcnt = 1;
    victim->lru_tick = ++tick;
    return victim;
}

struct buf *bread(uint64_t blockno)
{
    struct buf *b = bget(blockno);
    if (!b)
        return NULL;

    if (!b->valid) {
        if (dev_read(blockno, b->data) < 0) {
            b->refcnt--;
            return NULL;
        }
        b->valid = 1;
    }
    return b;
}

void bwrite(struct buf *b)
{
    b->dirty = 1;
}

void brelse(struct buf *b)
{
    if (b->dirty) {
        dev_write(b->blockno, b->data);
        b->dirty = 0;
    }
    if (b->refcnt > 0)
        b->refcnt--;
}

void bio_sync(void)
{
    for (int i = 0; i < NBUF; i++) {
        if (bcache[i].valid && bcache[i].dirty) {
            dev_write(bcache[i].blockno, bcache[i].data);
            bcache[i].dirty = 0;
        }
    }
}
