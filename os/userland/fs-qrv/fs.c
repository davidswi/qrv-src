/*
 * fs.c — qrvfs filesystem operations
 *
 * Inode read, block mapping, directory lookup, file read.
 * Based on the xv6 filesystem design, adapted for LP64 and QRV-OS.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sched.h>

#include "fs.h"
#include "bio.h"

/* Global superblock (read once at mount time) */
static struct qrvfs_super sb;

int qrvfs_init(void)
{
    struct buf *b;
    int retries;

    /* The block device may need a moment after its driver detaches.
     * Retry a few times with sched_yield() between attempts. */
    for (retries = 0; retries < 50; retries++) {
        b = bread(1);
        if (b)
            break;
        sched_yield();
    }
    if (!b)
        return -1;

    memcpy(&sb, b->data, sizeof(sb));
    brelse(b);

    if (sb.magic != QRVFS_MAGIC) {
        fprintf(stderr, "fs-qrv: bad magic 0x%x (expected 0x%x)\n",
                sb.magic, QRVFS_MAGIC);
        return -1;
    }

    if (sb.version != QRVFS_VERSION) {
        fprintf(stderr,
                "fs-qrv: unsupported on-disk version %u "
                "(this fs-qrv understands v%u). Rebuild image with mkfs-qrv.\n",
                sb.version, QRVFS_VERSION);
        return -1;
    }

    fprintf(stderr, "fs-qrv: qrvfs v%u, %lu blocks, %lu inodes\n",
            sb.version, (unsigned long)sb.size, (unsigned long)sb.ninodes);
    return 0;
}

const struct qrvfs_super *qrvfs_super(void)
{
    return &sb;
}

/* ----------------------------------------------------------------
 * Inode operations
 * ---------------------------------------------------------------- */

int qrvfs_iread(uint32_t inum, struct qrvfs_dinode *dip)
{
    if (inum == 0 || inum >= sb.ninodes)
        return -1;

    uint64_t bno = QRVFS_IBLOCK(inum, sb);
    struct buf *bp = bread(bno);
    if (!bp)
        return -1;

    struct qrvfs_dinode *src = (struct qrvfs_dinode *)bp->data + inum % QRVFS_IPB;
    *dip = *src;
    brelse(bp);
    return 0;
}

/* ----------------------------------------------------------------
 * Block mapping: logical block number -> physical block number
 *
 * Walks at most three index levels (single, double, triple indirect).
 * A zero anywhere on the walk means "block not allocated" - the caller
 * (qrvfs_readi) treats that as a sparse hole.
 * ---------------------------------------------------------------- */

/* Read a u64 slot from an index block; return 0 if the block can't be loaded. */
static uint64_t read_idx(uint64_t blkno, uint64_t slot)
{
    if (blkno == 0)
        return 0;

    struct buf *bp = bread(blkno);
    if (!bp)
        return 0;

    uint64_t addr = ((uint64_t *)bp->data)[slot];
    brelse(bp);
    return addr;
}

uint64_t qrvfs_bmap(const struct qrvfs_dinode *dip, uint64_t fbn)
{
    /* Direct blocks */
    if (fbn < QRVFS_NDIRECT)
        return dip->addrs[fbn];
    fbn -= QRVFS_NDIRECT;

    /* Single indirect */
    if (fbn < QRVFS_NINDIRECT)
        return read_idx(dip->addrs[QRVFS_SINGLE_IDX], fbn);
    fbn -= QRVFS_NINDIRECT;

    /* Double indirect: addrs[8] -> [512 ptrs] -> [512 ptrs] -> data */
    if (fbn < QRVFS_NINDIRECT2) {
        uint64_t l1 = fbn / QRVFS_NINDIRECT;
        uint64_t l2 = fbn % QRVFS_NINDIRECT;
        uint64_t b  = read_idx(dip->addrs[QRVFS_DOUBLE_IDX], l1);
        return read_idx(b, l2);
    }
    fbn -= QRVFS_NINDIRECT2;

    /* Triple indirect: addrs[9] -> [512] -> [512] -> [512] -> data */
    if (fbn < QRVFS_NINDIRECT3) {
        uint64_t l1 = fbn / QRVFS_NINDIRECT2;
        uint64_t r  = fbn % QRVFS_NINDIRECT2;
        uint64_t l2 = r / QRVFS_NINDIRECT;
        uint64_t l3 = r % QRVFS_NINDIRECT;
        uint64_t b1 = read_idx(dip->addrs[QRVFS_TRIPLE_IDX], l1);
        uint64_t b2 = read_idx(b1, l2);
        return read_idx(b2, l3);
    }

    /* Beyond maximum file size */
    return 0;
}

/* ----------------------------------------------------------------
 * Read file data
 * ---------------------------------------------------------------- */

ssize_t qrvfs_readi(const struct qrvfs_dinode *dip, void *dst, uint64_t off,
                  size_t n)
{
    if (off > dip->size)
        return 0;
    if (off + n > dip->size)
        n = (size_t)(dip->size - off);

    size_t total = 0;
    uint8_t *p = dst;

    while (total < n) {
        uint64_t fbn = (off + total) / QRVFS_BSIZE;
        uint64_t bno = qrvfs_bmap(dip, fbn);

        size_t boff = (size_t)((off + total) % QRVFS_BSIZE);
        size_t chunk = QRVFS_BSIZE - boff;
        if (chunk > n - total)
            chunk = n - total;

        if (bno == 0) {
            /* Sparse hole: POSIX says reads of holes return zero bytes,
             * not a short read. */
            memset(p + total, 0, chunk);
            total += chunk;
            continue;
        }

        struct buf *bp = bread(bno);
        if (!bp)
            break;

        memcpy(p + total, bp->data + boff, chunk);
        brelse(bp);

        total += chunk;
    }

    return (ssize_t)total;
}

/* ----------------------------------------------------------------
 * Directory lookup: find name in directory inode, return inum
 * ---------------------------------------------------------------- */

uint32_t qrvfs_dirlookup(const struct qrvfs_dinode *dip, const char *name)
{
    if (dip->type != QRVFS_T_DIR)
        return 0;

    struct qrvfs_dirent de;

    for (uint64_t off = 0; off < dip->size; off += sizeof(de)) {
        ssize_t n = qrvfs_readi(dip, &de, off, sizeof(de));
        if (n != sizeof(de))
            break;
        if (de.inum == 0)
            continue;
        if (strncmp(de.name, name, QRVFS_NAMESIZ) == 0)
            return de.inum;
    }
    return 0;
}

/* ----------------------------------------------------------------
 * Path resolution: walk from root (or given inode) to final inode
 * ---------------------------------------------------------------- */

uint32_t qrvfs_namei(const char *path)
{
    uint32_t inum = QRVFS_ROOTINO;
    struct qrvfs_dinode di;

    /* Skip leading slash */
    while (*path == '/')
        path++;

    /* Empty path = root */
    if (*path == '\0')
        return inum;

    while (*path) {
        if (qrvfs_iread(inum, &di) < 0)
            return 0;
        if (di.type != QRVFS_T_DIR)
            return 0;

        /* Extract next path component */
        const char *end = path;
        while (*end && *end != '/')
            end++;

        size_t len = (size_t)(end - path);
        if (len == 0) {
            path = end;
            while (*path == '/')
                path++;
            continue;
        }

        char name[QRVFS_NAMESIZ];
        if (len >= QRVFS_NAMESIZ)
            return 0;   /* name too long */
        memcpy(name, path, len);
        name[len] = '\0';

        uint32_t next = qrvfs_dirlookup(&di, name);
        if (next == 0)
            return 0;   /* not found */

        inum = next;
        path = end;
        while (*path == '/')
            path++;
    }

    return inum;
}
