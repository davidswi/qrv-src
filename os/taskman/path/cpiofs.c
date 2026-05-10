/*
 * cpiofs — read-only resource manager for the CPIO ramdisk.
 *
 * Mounts the in-memory CPIO archive (loaded by the kernel from the
 * "ramdisk" asinfo entry) at /rd/.  Files are read directly from the
 * archive data in physical memory — no copying needed.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <fcntl.h>
#include <limits.h>     /* PATH_MAX */
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/cpio.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/syspage.h>
#include <devctl/dcmd_all.h>
#include <externs.h>
#include "pinode.h"

/* --- CPIO archive location (filled in by cpiofs_init) --- */
static const uint8_t *cpio_base;
static size_t         cpio_size;
static dev_t          cpiofs_devno;

/* --- per-open state --- */
/* Both buffers below hold paths — bound by the system's PATH_MAX
 * rather than a magic literal.  POSIX guarantees at least 256;
 * our libc defines PATH_MAX = 1024 (include/limits.h). */
#define CPIOFS_PREFIX_MAX  PATH_MAX
#define CPIOFS_SYMLINK_MAX PATH_MAX

struct cpiofs_ocb {
    const uint8_t *data;    /* pointer into CPIO archive */
    uint32_t       size;    /* file size */
    uint32_t       mode;    /* file mode */
    off_t          pos;     /* current read position */
    char           prefix[CPIOFS_PREFIX_MAX]; /* directory path for readdir */
    int            prefix_len;
};

/* Maximum number of simultaneous opens (static pool, no malloc needed) */
#define CPIOFS_MAX_OCBS 32

static struct cpiofs_ocb ocb_pool[CPIOFS_MAX_OCBS];
static int ocb_inuse[CPIOFS_MAX_OCBS];

static struct cpiofs_ocb *ocb_alloc(void)
{
    for (int i = 0; i < CPIOFS_MAX_OCBS; i++) {
        if (!ocb_inuse[i]) {
            ocb_inuse[i] = 1;
            memset(&ocb_pool[i], 0, sizeof(ocb_pool[i]));
            return &ocb_pool[i];
        }
    }
    return NULL;
}

static void ocb_free(struct cpiofs_ocb *ocb)
{
    for (int i = 0; i < CPIOFS_MAX_OCBS; i++) {
        if (&ocb_pool[i] == ocb) {
            ocb_inuse[i] = 0;
            return;
        }
    }
}

/* ----------------------------------------------------------------
 * Connect function: open
 * ---------------------------------------------------------------- */
static int cpiofs_open(resmgr_context_t *ctp, io_open_t *msg,
                       void *extra, void *reserved)
{
    const char *path = msg->connect.path;

    DBGOUT("cpiofs_open: path='%s' scoid=0x%x pid=%d coid=%d\n",
            path, ctp->info.scoid, ctp->info.pid, ctp->info.coid);
    cpio_file_info_t info;

    /* Root directory open ("/rd/" itself) */
    if (path[0] == '\0' || (path[0] == '/' && path[1] == '\0')) {
        struct cpiofs_ocb *ocb = ocb_alloc();
        if (!ocb)
            return ENOMEM;
        ocb->data = NULL;
        ocb->size = 0;
        ocb->mode = S_IFDIR | 0555;
        ocb->pos = 0;
        ocb->prefix[0] = '\0';
        ocb->prefix_len = 0;
        if (resmgr_open_bind(ctp, ocb, 0) == -1) {
            ocb_free(ocb);
            return errno;
        }
        return EOK;
    }

    /* Strip leading slash if present */
    if (path[0] == '/')
        path++;

    if (!cpio_find_file(cpio_base, cpio_size, path, &info))
        return ENOENT;

    /* Follow symlinks (one level only).  Targets may be:
     *   - absolute (start with '/'): strip leading '/' and look up.
     *   - relative: resolve against the symlink's parent directory.
     * If the resolved target isn't in our archive we return ENOENT —
     * crossing-fs links (e.g. /etc → usr/conf) live as path-mgr
     * symlinks installed in bootimage_init, not as cpio entries.
     */
    if (S_ISLNK(info.mode)) {
        char target_buf[CPIOFS_SYMLINK_MAX];
        char resolved[CPIOFS_SYMLINK_MAX];
        const char *target = target_buf;
        size_t len = info.filesize;

        /* Refuse rather than truncate: a partial path is wrong. */
        if (len + 1 > sizeof(target_buf))
            return ENAMETOOLONG;
        memcpy(target_buf, info.data, len);
        target_buf[len] = '\0';

        if (target_buf[0] == '/') {
            target = target_buf + 1;
        } else {
            /* prepend parent dir of `path` */
            const char *slash = strrchr(path, '/');
            if (slash) {
                size_t parent_len = (size_t)(slash - path) + 1;
                if (parent_len + len + 1 > sizeof(resolved))
                    return ENAMETOOLONG;
                memcpy(resolved, path, parent_len);
                memcpy(resolved + parent_len, target_buf, len + 1);
                target = resolved;
            }
        }
        if (!cpio_find_file(cpio_base, cpio_size, target, &info))
            return ENOENT;
    }

    /* Only allow opening regular files and directories */
    if (!S_ISREG(info.mode) && !S_ISDIR(info.mode))
        return ENOSYS;

    struct cpiofs_ocb *ocb = ocb_alloc();
    if (!ocb)
        return ENOMEM;

    ocb->data = info.data;
    ocb->size = info.filesize;
    ocb->mode = info.mode;
    ocb->pos = 0;

    /* Store the directory prefix so readdir can filter correctly */
    if (S_ISDIR(info.mode)) {
        size_t plen = strlen(path);
        /* Refuse rather than truncate: a partial path is wrong. */
        if (plen + 1 > CPIOFS_PREFIX_MAX) {
            ocb_free(ocb);
            return ENAMETOOLONG;
        }
        memcpy(ocb->prefix, path, plen);
        ocb->prefix[plen] = '\0';
        ocb->prefix_len = (int)plen;
    } else {
        ocb->prefix[0] = '\0';
        ocb->prefix_len = 0;
    }

    if (resmgr_open_bind(ctp, ocb, 0) == -1) {
        ocb_free(ocb);
        return errno;
    }
    return EOK;
}

/* ----------------------------------------------------------------
 * IO functions: read, stat, lseek, close_ocb, readdir
 * ---------------------------------------------------------------- */
static int cpiofs_readdir(resmgr_context_t *ctp, io_read_t *msg, void *handle);

static int cpiofs_read(resmgr_context_t *ctp, io_read_t *msg, void *handle)
{
    struct cpiofs_ocb *ocb = handle;

    if (!ocb) {
        kprintf("cpiofs: NULL OCB in %s (pid=%d tid=%d)\n",
                __func__, ctp->info.pid, ctp->info.tid);
        return EBADF;
    }

    if (S_ISDIR(ocb->mode))
        return cpiofs_readdir(ctp, msg, handle);

    if (!ocb->data)
        return EBADF;

    switch (msg->i.xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    case _IO_XTYPE_OFFSET: {
        struct _xtype_offset *xoff = (void *)(&msg->i + 1);
        ocb->pos = xoff->offset;
        break;
    }
    default:
        return ENOSYS;
    }

    size_t nbytes = msg->i.nbytes;
    if (ocb->pos >= (off_t)ocb->size) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    size_t avail = (size_t)(ocb->size - (uint32_t)ocb->pos);
    if (nbytes > avail)
        nbytes = avail;

    /* Reply directly from the in-memory CPIO data */
    SETIOV(ctp->iov, (void *)(ocb->data + ocb->pos), nbytes);
    ocb->pos += (off_t)nbytes;

    _IO_SET_READ_NBYTES(ctp, nbytes);
    return _RESMGR_NPARTS(1);
}

static int cpiofs_stat(resmgr_context_t *ctp, io_stat_t *msg, void *handle)
{
    struct cpiofs_ocb *ocb = handle;

    if (!ocb) {
        kprintf("cpiofs: NULL OCB in %s (pid=%d tid=%d)\n",
                __func__, ctp->info.pid, ctp->info.tid);
        return EBADF;
    }

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.st_mode = ocb->mode;
    msg->o.st_size = (off_t)ocb->size;
    msg->o.st_nlink = 1;
    msg->o.st_dev = (ctp->info.srcnd << ND_NODE_BITS) | path_devno;
    msg->o.st_rdev = (ctp->info.srcnd << ND_NODE_BITS) | cpiofs_devno;

    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

static int cpiofs_lseek(resmgr_context_t *ctp, io_lseek_t *msg, void *handle)
{
    struct cpiofs_ocb *ocb = handle;
    off_t newpos;

    if (!ocb) {
        kprintf("cpiofs: NULL OCB in %s (pid=%d tid=%d)\n",
                __func__, ctp->info.pid, ctp->info.tid);
        return EBADF;
    }

    switch (msg->i.whence) {
    case SEEK_SET:
        newpos = (off_t)msg->i.offset;
        break;
    case SEEK_CUR:
        newpos = ocb->pos + (off_t)msg->i.offset;
        break;
    case SEEK_END:
        newpos = (off_t)ocb->size + (off_t)msg->i.offset;
        break;
    default:
        return EINVAL;
    }

    if (newpos < 0)
        return EINVAL;

    ocb->pos = newpos;

    /* Combined message (lseek + read): just update position, no reply */
    if (ctp->rcvid == 0)
        return EOK;

    msg->o = (uint64_t)ocb->pos;
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

static int cpiofs_close_ocb(resmgr_context_t *ctp, void *reserved, void *handle)
{
    if (!handle) {
        kprintf("cpiofs: NULL OCB in %s (pid=%d tid=%d)\n",
                __func__, ctp->info.pid, ctp->info.tid);
        return EOK;
    }
    ocb_free(handle);
    return EOK;
}

/* Readdir context for the CPIO iteration callback */
struct readdir_ctx {
    resmgr_context_t *ctp;
    struct dirent     *dp;
    size_t             max_bytes;
    size_t             used_bytes;
    int                entry_idx;
    int                skip;        /* entries to skip (for offset) */
    const char        *prefix;      /* directory prefix filter */
    int                prefix_len;
};

static void readdir_cb(const cpio_file_info_t *info, void *user_data)
{
    struct readdir_ctx *ctx = user_data;
    const char *name = info->filename;

    /* Filter: only entries under the directory prefix */
    if (ctx->prefix_len > 0) {
        if (strncmp(name, ctx->prefix, (size_t)ctx->prefix_len) != 0)
            return;
        name += ctx->prefix_len;
        if (name[0] == '/')
            name++;
    }

    /* Skip empty names and subdirectory entries (containing '/') */
    if (name[0] == '\0')
        return;
    if (strchr(name, '/'))
        return;

    /* Skip entries before the read offset */
    if (ctx->entry_idx < ctx->skip) {
        ctx->entry_idx++;
        return;
    }

    size_t reclen = offsetof(struct dirent, d_name) + strlen(name) + 1;
    reclen = (reclen + 7) & ~(size_t)7;  /* align to 8 bytes */

    if (ctx->used_bytes + reclen > ctx->max_bytes)
        return;

    struct dirent *dp = (struct dirent *)((char *)ctx->dp + ctx->used_bytes);
    dp->d_ino = (ino_t)(ctx->entry_idx + 1);
    dp->d_reclen = (_Uint16t)reclen;
    dp->d_namelen = (_Uint16t)strlen(name);
    memcpy(dp->d_name, name, strlen(name) + 1);

    ctx->used_bytes += reclen;
    ctx->entry_idx++;
}

static int cpiofs_readdir(resmgr_context_t *ctp, io_read_t *msg, void *handle)
{
    struct cpiofs_ocb *ocb = handle;

    if (!S_ISDIR(ocb->mode))
        return ENOTDIR;

    /* Use the message buffer area for directory entries */
    struct dirent *dp = (struct dirent *)(void *)msg;
    struct readdir_ctx ctx = {
        .ctp = ctp,
        .dp = dp,
        .max_bytes = msg->i.nbytes,
        .used_bytes = 0,
        .entry_idx = 0,
        .skip = (int)ocb->pos,
        .prefix = ocb->prefix_len > 0 ? ocb->prefix : NULL,
        .prefix_len = ocb->prefix_len,
    };

    cpio_iterate(cpio_base, cpio_size, readdir_cb, &ctx);

    /* Update position for next readdir call */
    ocb->pos = ctx.entry_idx;

    _IO_SET_READ_NBYTES(ctp, ctx.used_bytes);
    if (ctx.used_bytes > 0) {
        SETIOV(ctp->iov, dp, ctx.used_bytes);
        return _RESMGR_NPARTS(1);
    }
    return EOK;
}

static int cpiofs_devctl(resmgr_context_t *ctp, io_devctl_t *msg, void *handle)
{
    (void)handle;
    DBGOUT("cpiofs_devctl: dcmd=0x%x pid=%d\n", msg->i.dcmd, ctp->info.pid);

    if (msg->i.dcmd == DCMD_ALL_SETFLAGS)
        return EOK;

    if (msg->i.dcmd == DCMD_ALL_GETMOUNTFLAGS) {
        /* Report as read-only but NOT noexec — executables are allowed */
        int flags = _MOUNT_READONLY;
        memset(&msg->o, 0, sizeof(msg->o));
        msg->o.ret_val = EOK;
        msg->o.nbytes = sizeof(flags);
        memcpy(&msg->o + 1, &flags, sizeof(flags));
        return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + sizeof(flags));
    }

    return ENOSYS;
}

static int cpiofs_mmap(resmgr_context_t *ctp, io_mmap_t *msg, void *handle)
{
    struct cpiofs_ocb *oldocb = handle;
    struct cpiofs_ocb *ocb;

    if (!oldocb) {
        kprintf("cpiofs: NULL OCB in %s (pid=%d tid=%d)\n",
                __func__, ctp->info.pid, ctp->info.tid);
        return EBADF;
    }

    DBGOUT("cpiofs_mmap: coid=%d pid=%d prot=%x offset=%lx\n",
            msg->i.info.coid, msg->i.info.pid,
            msg->i.prot, (unsigned long)msg->i.offset);

    /*
     * Create a new OCB for the memory manager's connection.
     * The memmgr sends _IO_MMAP on a fresh ConnectAttach — we must
     * bind an OCB to that connection so subsequent proc_read calls
     * (MsgSendv on the memmgr's coid) find the file data.
     */
    if (!(ocb = ocb_alloc()))
        return ENOMEM;

    ocb->data = oldocb->data;
    ocb->size = oldocb->size;
    ocb->mode = oldocb->mode;
    ocb->pos = 0;

    if (resmgr_open_bind(ctp, ocb, 0) == -1) {
        ocb_free(ocb);
        return errno;
    }

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.coid = ctp->info.coid;

    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

/* ----------------------------------------------------------------
 * Function tables and initialization
 * ---------------------------------------------------------------- */
static const resmgr_io_funcs_t cpiofs_io_funcs = {
    _RESMGR_IO_NFUNCS,
    cpiofs_read,      /* read */
    0,                /* write */
    cpiofs_close_ocb, /* close_ocb */
    cpiofs_stat,      /* stat */
    0,                /* notify */
    cpiofs_devctl,    /* devctl */
    0,                /* unblock */
    0,                /* pathconf */
    cpiofs_lseek,     /* lseek */
    0,                /* chmod */
    0,                /* chown */
    0,                /* utime */
    0,                /* openfd */
    0,                /* fdinfo */
    0,                /* lock */
    0,                /* space */
    0,                /* shutdown */
    cpiofs_mmap,      /* mmap */
    0,                /* msg */
    0,                /* reserved */
    0,                /* dup */
    0,                /* close_dup */
};

static const resmgr_connect_funcs_t cpiofs_connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    cpiofs_open,
};

/* Walk asinfo callback to find the ramdisk */
static int find_ramdisk(struct asinfo_entry *as, char *name, void *data)
{
    (void)name;
    (void)data;
    cpio_base = (const uint8_t *)(uintptr_t)as->start;
    cpio_size = (size_t)(as->end - as->start + 1);
    return 0; /* stop after first match */
}

int cpiofs_init(void)
{
    resmgr_attr_t rattr;

    /* Locate the CPIO archive in physical memory */
    walk_asinfo("ramdisk", find_ramdisk, NULL);
    if (!cpio_base || !cpio_size) {
        kprintf("cpiofs: ramdisk not found in asinfo\n");
        return -1;
    }

    if (!cpio_check_valid(cpio_base, cpio_size)) {
        kprintf("cpiofs: invalid CPIO archive at %p\n", cpio_base);
        return -1;
    }

    LOGF_D("cpiofs: CPIO archive at %p, %lu bytes\n",
            cpio_base, (unsigned long)cpio_size);

    memset(&rattr, 0, sizeof(rattr));
    rattr.flags = RESMGR_FLAG_CROSS_ENDIAN;
    /* Mount the CPIO image at the namespace root.  Other resmgrs
     * (procfs at /proc, sysfs at /sys, devnull at /dev/null, …) are
     * mounted on more-specific paths and win the longest-prefix match.
     * fs-qrv mounted at /usr by init takes everything under /usr away
     * from cpio. */
    if (resmgr_attach(dpp, &rattr, "/", 0, _RESMGR_FLAG_DIR,
                      &cpiofs_connect_funcs, &cpiofs_io_funcs, 0) == -1) {
        kprintf("cpiofs: resmgr_attach failed\n");
        return -1;
    }

    rsrcdbmgr_proc_devno("rd", &cpiofs_devno, -1, 0);

    return 0;
}
