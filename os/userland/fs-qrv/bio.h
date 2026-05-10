/*
 * bio.h — block I/O layer for fs-qrv
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _QRVFS_BIO_H
#define _QRVFS_BIO_H

#include <stdint.h>
#include "fs.h"

/* Buffer cache entry */
struct buf {
    uint64_t blockno;
    int      valid;
    int      dirty;
    uint32_t refcnt;
    uint32_t lru_tick;
    uint8_t  data[QRVFS_BSIZE];
};

/* Initialize block I/O layer. devpath = "/dev/vblk0" */
int  bio_init(const char *devpath);

/* Read block; returns pointer to cached data (valid until next bread) */
struct buf *bread(uint64_t blockno);

/* Mark buffer dirty (will be written on brelse or sync) */
void bwrite(struct buf *b);

/* Release buffer (write if dirty) */
void brelse(struct buf *b);

/* Flush all dirty buffers to disk */
void bio_sync(void);

#endif /* _QRVFS_BIO_H */
