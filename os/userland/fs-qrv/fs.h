/*
 * QRV Operating System — qrvfs on-disk format
 *
 * A simple Unix filesystem inspired by xv6, redesigned for LP64.
 * Shared between fs-qrv (resource manager) and mkfs (host tool).
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#ifndef _QRVFS_FS_H
#define _QRVFS_FS_H

#include <stdint.h>

/* -----------------------------------------------------------
 * Fundamental constants
 * ----------------------------------------------------------- */

#define QRVFS_MAGIC       0x51525631      /* "QRV1" */
#define QRVFS_VERSION     2
#define QRVFS_BSIZE       4096            /* block size (bytes) */
#define QRVFS_ROOTINO     1               /* root directory inode number */

/* Inode types */
#define QRVFS_T_FREE      0
#define QRVFS_T_DIR       1
#define QRVFS_T_FILE      2
#define QRVFS_T_SLINK     3
#define QRVFS_T_DEV       4

/* Block pointers per inode.
 *
 * addrs[] layout (10 u64 slots, 80 bytes total):
 *   addrs[0..6]  - 7 direct       (28 KiB)
 *   addrs[7]     - single indirect (2 MiB)
 *   addrs[8]     - double indirect (1 GiB)
 *   addrs[9]     - triple indirect (512 GiB)
 *
 * Maximum file size: ~512 GiB; the practical 4 GiB target is comfortably
 * within the double-indirect region.
 */
#define QRVFS_NDIRECT     7
#define QRVFS_NINDIRECT   (QRVFS_BSIZE / sizeof(uint64_t))    /* 512 */
#define QRVFS_NINDIRECT2  (QRVFS_NINDIRECT * QRVFS_NINDIRECT) /* 262144 */
#define QRVFS_NINDIRECT3  (QRVFS_NINDIRECT2 * QRVFS_NINDIRECT)

/* Slot positions inside addrs[] */
#define QRVFS_SINGLE_IDX  (QRVFS_NDIRECT)         /* addrs[7] */
#define QRVFS_DOUBLE_IDX  (QRVFS_NDIRECT + 1)     /* addrs[8] */
#define QRVFS_TRIPLE_IDX  (QRVFS_NDIRECT + 2)     /* addrs[9] */
#define QRVFS_NADDRS      (QRVFS_NDIRECT + 3)     /* 10 — must match dinode */

/* Maximum addressable file block number (count, not index) */
#define QRVFS_MAXFILE     (QRVFS_NDIRECT + QRVFS_NINDIRECT \
                          + QRVFS_NINDIRECT2 + QRVFS_NINDIRECT3)

/* Directory entry name length (including NUL) */
#define QRVFS_NAMESIZ     252

/* Derived constants */
#define QRVFS_IPB         (QRVFS_BSIZE / 128)               /* 32 inodes/block */
#define QRVFS_DPB         (QRVFS_BSIZE / 256)               /* 16 dirents/block */
#define QRVFS_BPB         (QRVFS_BSIZE * 8)                 /* bitmap bits/block */

/* Block containing inode i */
#define QRVFS_IBLOCK(i, sb)   ((i) / QRVFS_IPB + (sb).inodestart)

/* Block containing bit for block b */
#define QRVFS_BBLOCK(b, sb)   ((b) / QRVFS_BPB + (sb).bmapstart)

/* -----------------------------------------------------------
 * On-disk superblock (block 1)
 * ----------------------------------------------------------- */

struct qrvfs_super {
    uint32_t magic;         /* must be QRVFS_MAGIC */
    uint32_t version;       /* format version */
    uint64_t size;          /* total blocks in filesystem */
    uint64_t nblocks;       /* number of data blocks */
    uint64_t ninodes;       /* number of inodes */
    uint64_t nlog;          /* log blocks (reserved for future journal) */
    uint64_t logstart;      /* first log block number */
    uint64_t inodestart;    /* first inode block number */
    uint64_t bmapstart;     /* first bitmap block number */
    uint64_t datastart;     /* first data block number */
};

/* -----------------------------------------------------------
 * On-disk inode (128 bytes)
 * ----------------------------------------------------------- */

struct qrvfs_dinode {
    uint16_t type;          /* QRVFS_T_* */
    uint16_t nlink;         /* number of directory links */
    uint32_t mode;          /* permission bits (lower 12 bits of mode_t) */
    uint32_t uid;           /* owner user id */
    uint32_t gid;           /* owner group id */
    uint64_t size;          /* file size in bytes */
    uint64_t atime;         /* access time (seconds since epoch) */
    uint64_t mtime;         /* modification time */
    uint64_t ctime;         /* status change time */
    uint64_t addrs[QRVFS_NADDRS];   /* 7 direct + single + double + triple */
};

/* Compile-time check: inode must be exactly 128 bytes */
_Static_assert(sizeof(struct qrvfs_dinode) == 128,
               "qrvfs_dinode must be 128 bytes");
_Static_assert(QRVFS_NADDRS == 10,
               "qrvfs_dinode addrs[] must hold 10 u64 slots (80 bytes)");

/* -----------------------------------------------------------
 * On-disk directory entry (256 bytes)
 * ----------------------------------------------------------- */

struct qrvfs_dirent {
    uint32_t inum;          /* inode number (0 = empty slot) */
    char     name[QRVFS_NAMESIZ]; /* NUL-terminated filename (max 251 chars) */
};

_Static_assert(sizeof(struct qrvfs_dirent) == 256,
               "qrvfs_dirent must be 256 bytes");

#endif /* _QRVFS_FS_H */
