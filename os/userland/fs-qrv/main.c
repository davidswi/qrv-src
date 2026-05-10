/*
 * fs-qrv — Unix filesystem resource manager for QRV-OS
 *
 * Reads a qrvfs filesystem from a block device and serves it as a
 * resource manager at a given mountpoint.  Invoked either directly
 * (e.g. `fs-qrv /dev/vblk0 /disk`) or via /bin/mount, which spawns
 * us as `fs-qrv [-o opts] <device> <mountpoint>`.
 *
 * Read-only for now; designed for easy addition of write support.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

/* Override resmgr types BEFORE including headers */
struct fs_ocb;
#define RESMGR_OCB_T  struct fs_ocb
#define RESMGR_HANDLE_T void

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/iomsg.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/procmgr.h>
#include <devctl/dcmd_all.h>

#include "fs.h"
#include "bio.h"

/* Declared in fs.c */
int      qrvfs_init(void);
const struct qrvfs_super *qrvfs_super(void);
int      qrvfs_iread(uint32_t inum, struct qrvfs_dinode *dip);
uint64_t qrvfs_bmap(const struct qrvfs_dinode *dip, uint64_t fbn);
ssize_t  qrvfs_readi(const struct qrvfs_dinode *dip, void *dst,
                    uint64_t off, size_t n);
uint32_t qrvfs_dirlookup(const struct qrvfs_dinode *dip, const char *name);
uint32_t qrvfs_namei(const char *path);

/* Maximum iov parts for a single read reply (one per 4K block) */
#define FS_READ_MAX_IOV 32

/* -----------------------------------------------------------
 * Open control block (per-open state)
 * ----------------------------------------------------------- */

struct fs_ocb {
    uint32_t         inum;   /* inode number */
    struct qrvfs_dinode di;    /* cached on-disk inode */
    off_t            pos;    /* current file position */
    int              inuse;  /* 1 if allocated */
};

#define MAX_OCBS 64
static struct fs_ocb ocb_pool[MAX_OCBS];

static struct fs_ocb *ocb_alloc(void)
{
    for (int i = 0; i < MAX_OCBS; i++) {
        if (!ocb_pool[i].inuse) {
            memset(&ocb_pool[i], 0, sizeof(ocb_pool[i]));
            ocb_pool[i].inuse = 1;
            return &ocb_pool[i];
        }
    }
    return NULL;
}

static void ocb_free(struct fs_ocb *ocb)
{
    ocb->inuse = 0;
}

/* -----------------------------------------------------------
 * Convert qrvfs inode to mode_t for struct stat
 * ----------------------------------------------------------- */

static mode_t qrvfs_mode(const struct qrvfs_dinode *di)
{
    mode_t m = di->mode & 07777;
    switch (di->type) {
    case QRVFS_T_DIR:   m |= S_IFDIR; break;
    case QRVFS_T_FILE:  m |= S_IFREG; break;
    case QRVFS_T_SLINK: m |= S_IFLNK; break;
    case QRVFS_T_DEV:   m |= S_IFCHR; break;
    default: break;
    }
    return m;
}

/* -----------------------------------------------------------
 * Connect function: open (path resolution)
 * ----------------------------------------------------------- */

static int fs_open(resmgr_context_t *ctp, io_open_t *msg,
                   void *handle, void *extra)
{
    (void)handle;
    (void)extra;

    const char *path = msg->connect.path;
    uint32_t inum = qrvfs_namei(path);
    if (inum == 0)
        return ENOENT;

    struct fs_ocb *ocb = ocb_alloc();
    if (!ocb)
        return ENOMEM;

    ocb->inum = inum;
    if (qrvfs_iread(inum, &ocb->di) < 0) {
        ocb_free(ocb);
        return EIO;
    }
    ocb->pos = 0;

    if (resmgr_open_bind(ctp, ocb, NULL) == -1) {
        ocb_free(ocb);
        return errno;
    }
    return EOK;
}

/* -----------------------------------------------------------
 * IO: read (files and directories)
 * ----------------------------------------------------------- */

static int fs_readdir(resmgr_context_t *ctp, io_read_t *msg,
                      struct fs_ocb *ocb);

static int fs_read(resmgr_context_t *ctp, io_read_t *msg,
                   struct fs_ocb *ocb)
{
    if (ocb->di.type == QRVFS_T_DIR)
        return fs_readdir(ctp, msg, ocb);

    /* Save fields before msg buffer is reused */
    unsigned xtype = msg->i.xtype;
    size_t nbytes = msg->i.nbytes;

    /* Handle pread via _IO_XTYPE_OFFSET */
    off_t readpos = ocb->pos;
    switch (xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    case _IO_XTYPE_OFFSET: {
        struct _xtype_offset *xoff = (void *)(&msg->i + 1);
        readpos = (off_t)xoff->offset;
        break;
    }
    default:
        return ENOSYS;
    }

    if (readpos >= (off_t)ocb->di.size) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    size_t avail = (size_t)(ocb->di.size - (uint64_t)readpos);
    if (nbytes > avail)
        nbytes = avail;

    /*
     * Build iov parts pointing directly into the block cache.
     * Each block is 4096 bytes; a read may span multiple blocks.
     * Maximum iov parts = nbytes/QRVFS_BSIZE + 1 (for partial blocks).
     */
    iov_t iov[FS_READ_MAX_IOV];
    int nparts = 0;
    size_t total = 0;

    while (total < nbytes && nparts < FS_READ_MAX_IOV) {
        uint64_t fbn = ((uint64_t)readpos + total) / QRVFS_BSIZE;
        uint64_t bno = qrvfs_bmap(&ocb->di, fbn);
        if (bno == 0)
            break;

        struct buf *bp = bread(bno);
        if (!bp)
            break;

        size_t boff = (size_t)(((uint64_t)readpos + total) % QRVFS_BSIZE);
        size_t chunk = QRVFS_BSIZE - boff;
        if (chunk > nbytes - total)
            chunk = nbytes - total;

        SETIOV(&iov[nparts], bp->data + boff, chunk);
        nparts++;
        total += chunk;

        /* Don't brelse — keep blocks pinned until reply is sent.
         * The block cache is static and doesn't evict pinned blocks
         * during a single dispatch cycle. */
    }

    if (total == 0) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    /* Advance file position for normal reads (not pread) */
    if ((xtype & _IO_XTYPE_MASK) == _IO_XTYPE_NONE)
        ocb->pos += (off_t)total;

    _IO_SET_READ_NBYTES(ctp, (ssize_t)total);

    /* Copy iov array into ctp->iov */
    memcpy(ctp->iov, iov, (size_t)nparts * sizeof(iov_t));
    return _RESMGR_NPARTS(nparts);
}

/* -----------------------------------------------------------
 * IO: readdir
 * ----------------------------------------------------------- */

static int fs_readdir(resmgr_context_t *ctp, io_read_t *msg,
                      struct fs_ocb *ocb)
{
    size_t max_bytes = msg->i.nbytes;
    struct dirent *dp = (struct dirent *)(void *)msg;
    size_t used = 0;

    /* ocb->pos counts directory entries already returned */
    int skip = (int)ocb->pos;
    int idx = 0;
    struct qrvfs_dirent de;

    for (uint64_t off = 0; off < ocb->di.size; off += sizeof(de)) {
        ssize_t n = qrvfs_readi(&ocb->di, &de, off, sizeof(de));
        if (n != sizeof(de))
            break;
        if (de.inum == 0)
            continue;

        if (idx < skip) {
            idx++;
            continue;
        }

        size_t namelen = strlen(de.name); /* name is always NUL-terminated in qrvfs */
        size_t reclen = offsetof(struct dirent, d_name) + namelen + 1;
        reclen = (reclen + 7) & ~(size_t)7;  /* align to 8 bytes */

        if (used + reclen > max_bytes)
            break;

        struct dirent *ep = (struct dirent *)((char *)dp + used);
        ep->d_ino = de.inum;
        ep->d_reclen = (_Uint16t)reclen;
        ep->d_namelen = (_Uint16t)namelen;
        memcpy(ep->d_name, de.name, namelen);
        ep->d_name[namelen] = '\0';

        used += reclen;
        idx++;
    }

    ocb->pos = idx;

    _IO_SET_READ_NBYTES(ctp, used);
    if (used > 0) {
        SETIOV(ctp->iov, dp, used);
        return _RESMGR_NPARTS(1);
    }
    return EOK;
}

/* -----------------------------------------------------------
 * IO: stat
 * ----------------------------------------------------------- */

static int fs_stat(resmgr_context_t *ctp, io_stat_t *msg,
                   struct fs_ocb *ocb)
{

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.st_ino   = ocb->inum;
    msg->o.st_mode  = qrvfs_mode(&ocb->di);
    msg->o.st_nlink = ocb->di.nlink;
    msg->o.st_uid   = (uid_t)ocb->di.uid;
    msg->o.st_gid   = (gid_t)ocb->di.gid;
    msg->o.st_size  = (off_t)ocb->di.size;
    msg->o.st_atime = (time_t)ocb->di.atime;
    msg->o.st_mtime = (time_t)ocb->di.mtime;
    msg->o.st_ctime = (time_t)ocb->di.ctime;
    msg->o.st_blksize = QRVFS_BSIZE;
    msg->o.st_blocks  = (blkcnt_t)((ocb->di.size + QRVFS_BSIZE - 1) / QRVFS_BSIZE);

    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

/* -----------------------------------------------------------
 * IO: lseek
 * ----------------------------------------------------------- */

static int fs_lseek(resmgr_context_t *ctp, io_lseek_t *msg,
                    struct fs_ocb *ocb)
{
    off_t newpos;

    switch (msg->i.whence) {
    case SEEK_SET:
        newpos = (off_t)msg->i.offset;
        break;
    case SEEK_CUR:
        newpos = ocb->pos + (off_t)msg->i.offset;
        break;
    case SEEK_END:
        newpos = (off_t)ocb->di.size + (off_t)msg->i.offset;
        break;
    default:
        return EINVAL;
    }

    if (newpos < 0)
        return EINVAL;

    ocb->pos = newpos;

    /* Combined message (e.g. lseek+read from proc_read): don't reply,
     * let the resmgr framework dispatch the next message in the chain.
     * Replying here would unblock the client's MsgSend prematurely. */
    if (msg->i.combine_len & _IO_COMBINE_FLAG)
        return EOK;

    msg->o = (uint64_t)ocb->pos;
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

/* -----------------------------------------------------------
 * IO: close_ocb
 * ----------------------------------------------------------- */

static int fs_close_ocb(resmgr_context_t *ctp, void *reserved,
                        struct fs_ocb *ocb)
{
    (void)ctp;
    (void)reserved;
    ocb_free(ocb);
    return EOK;
}

static int fs_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                     struct fs_ocb *ocb)
{
    (void)ocb;

    if (msg->i.dcmd == DCMD_ALL_SETFLAGS)
        return EOK;

    if (msg->i.dcmd == DCMD_ALL_GETMOUNTFLAGS) {
        /* Read-only filesystem, but executables are allowed */
        int flags = _MOUNT_READONLY;
        memset(&msg->o, 0, sizeof(msg->o));
        msg->o.ret_val = EOK;
        msg->o.nbytes = sizeof(flags);
        memcpy(&msg->o + 1, &flags, sizeof(flags));
        return _RESMGR_PTR(ctp, &msg->o,
                           sizeof(msg->o) + sizeof(flags));
    }

    return ENOSYS;
}

/* -----------------------------------------------------------
 * Function tables and main
 * ----------------------------------------------------------- */

static const resmgr_io_funcs_t fs_io_funcs = {
    _RESMGR_IO_NFUNCS,
    fs_read,        /* read */
    NULL,           /* write (NYI) */
    fs_close_ocb,   /* close_ocb */
    fs_stat,        /* stat */
    NULL,           /* notify */
    fs_devctl,      /* devctl */
    NULL,           /* unblock */
    NULL,           /* pathconf */
    fs_lseek,       /* lseek */
};

static const resmgr_connect_funcs_t fs_connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    fs_open,
};

/*
 * Parse one "-o" argument: a comma-separated list of options.
 * Only "ro"/"rw" are meaningful today (we're read-only either way);
 * the rest are accepted silently so the standard /bin/mount spawn
 * (which passes through whatever the user typed) doesn't fail.
 */
static void parse_o_opts(const char *s)
{
    char *buf = strdup(s);
    char *saveptr, *tok;
    for (tok = strtok_r(buf, ",", &saveptr); tok;
         tok = strtok_r(NULL, ",", &saveptr)) {
        /* ro/rw: both map to read-only for now (writes NYI) */
        if (strcmp(tok, "ro") == 0 || strcmp(tok, "rw") == 0)
            continue;
        /* silently ignore other mount options */
    }
    free(buf);
}

static void usage(void)
{
    fprintf(stderr,
            "usage: fs-qrv [-o options] <device> <mountpoint>\n");
}

int main(int argc, char *argv[])
{
    const char *devpath;
    const char *mountpoint;
    int opt;

    while ((opt = getopt(argc, argv, "o:")) != -1) {
        switch (opt) {
        case 'o':
            parse_o_opts(optarg);
            break;
        default:
            usage();
            return 1;
        }
    }

    if (optind + 2 != argc) {
        usage();
        return 1;
    }
    devpath    = argv[optind];
    mountpoint = argv[optind + 1];

    /* Initialize block I/O */
    if (bio_init(devpath) < 0) {
        fprintf(stderr, "fs-qrv: cannot open %s: %s\n",
                devpath, strerror(errno));
        return 1;
    }

    /* Read and verify superblock */
    if (qrvfs_init() < 0) {
        fprintf(stderr, "fs-qrv: filesystem init failed\n");
        return 1;
    }

    /* Set up dispatch and resource manager */
    dispatch_t *dpp = dispatch_create();
    if (!dpp) {
        fprintf(stderr, "fs-qrv: dispatch_create failed\n");
        return 1;
    }

    resmgr_attr_t rattr;
    memset(&rattr, 0, sizeof(rattr));
    rattr.nparts_max = FS_READ_MAX_IOV;

    int id = resmgr_attach(dpp, &rattr, mountpoint, _FTYPE_ANY,
                           _RESMGR_FLAG_DIR, &fs_connect_funcs,
                           &fs_io_funcs, NULL);
    if (id == -1) {
        fprintf(stderr, "fs-qrv: resmgr_attach(\"%s\") failed: %s\n",
                mountpoint, strerror(errno));
        return 1;
    }

    fprintf(stderr, "fs-qrv: mounted qrvfs at %s (dev=%s)\n",
            mountpoint, devpath);

    /* Detach from parent — we're initialized and ready to serve */
    procmgr_detach(EXIT_SUCCESS);

    /* Dispatch loop */
    dispatch_context_t *dctp = dispatch_context_alloc(dpp);
    for (;;) {
        dctp = dispatch_block(dctp);
        if (dctp)
            dispatch_handler(dctp);
    }

    return 0;
}
