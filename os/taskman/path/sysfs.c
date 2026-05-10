/*
 * sysfs — synthesized read-only resource manager mounted at /sys.
 *
 * Linux-style sister to /proc.  /proc keeps just per-pid directories;
 * everything that's "the kernel describing itself" lives here.
 *
 * Initial entries:
 *   /sys/cmdline   — kernel boot command line (read from syspage)
 *   /sys/version   — QRV_VERSION_STRING " " QRV_BUILD_DATE
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/syspage.h>
#include <devctl/dcmd_all.h>
#include <externs.h>
#include <generated/autoconf.h>     /* CONFIG_MAX_BOOTLINE_SIZE */
#include <qrv_version.h>
#include "pinode.h"

/*
 * Buffer sizes derived from the actual constraints they bound.
 * A hardcoded literal here would silently truncate /sys/cmdline if
 * a future Kconfig change bumps CONFIG_MAX_BOOTLINE_SIZE.
 */

/* QRV_VERSION_STRING + ' ' + QRV_BUILD_DATE + '\n' + NUL.
   sizeof on a string literal includes the NUL — we add one extra
   for the separator + newline; the second NUL is absorbed. */
#define SYSFS_VERSION_BUFSZ (sizeof(QRV_VERSION_STRING) + sizeof(QRV_BUILD_DATE) + 2)

/* boot_command_line + '\n' + NUL.  Tracks the kernel-side limit. */
#define SYSFS_CMDLINE_BUFSZ (CONFIG_MAX_BOOTLINE_SIZE + 2)

/* board_compatible[128] in board.c, with '\n' + NUL. */
#define SYSFS_BOARD_BUFSZ   (128 + 2)

static dev_t sysfs_devno;

/* The two synthesized files.  Content is materialised once at
 * sysfs_init time and stays valid for the life of taskman. */
static char        sysfs_cmdline[SYSFS_CMDLINE_BUFSZ];
static const char *sysfs_cmdline_ptr;    /* always = sysfs_cmdline */
static size_t      sysfs_cmdline_len;
static char        sysfs_version[SYSFS_VERSION_BUFSZ];
static const char *sysfs_version_ptr;    /* always = sysfs_version */
static size_t      sysfs_version_len;
static char        sysfs_board[SYSFS_BOARD_BUFSZ];
static const char *sysfs_board_ptr;      /* always = sysfs_board */
static size_t      sysfs_board_len;

/* Per-open state.  mode + (data, size) is enough — readdir uses pos. */
struct sysfs_ocb {
    uint32_t    mode;
    const char *data;
    size_t      size;
    off_t       pos;
};

#define SYSFS_MAX_OCBS 16
static struct sysfs_ocb ocb_pool[SYSFS_MAX_OCBS];
static int              ocb_inuse[SYSFS_MAX_OCBS];

/* Static directory listing.  Order matters — readdir walks it. */
struct sysfs_entry {
    const char         *name;
    const char * const *content_ptr;        /* indirection so resolve_path picks up post-init values */
    const size_t       *content_len_ptr;
};

static const struct sysfs_entry sysfs_entries[] = {
    { "board",    &sysfs_board_ptr,   &sysfs_board_len   },
    { "cmdline",  &sysfs_cmdline_ptr, &sysfs_cmdline_len },
    { "version",  &sysfs_version_ptr, &sysfs_version_len },
};
#define SYSFS_NENTRIES ((int)(sizeof(sysfs_entries) / sizeof(sysfs_entries[0])))

static struct sysfs_ocb *ocb_alloc(void)
{
    for (int i = 0; i < SYSFS_MAX_OCBS; i++) {
        if (!ocb_inuse[i]) {
            ocb_inuse[i] = 1;
            memset(&ocb_pool[i], 0, sizeof(ocb_pool[i]));
            return &ocb_pool[i];
        }
    }
    return NULL;
}

static void ocb_free(struct sysfs_ocb *ocb)
{
    for (int i = 0; i < SYSFS_MAX_OCBS; i++) {
        if (&ocb_pool[i] == ocb) {
            ocb_inuse[i] = 0;
            return;
        }
    }
}

/* Resolve a path relative to /sys.  Sets out_data/out_len for files,
 * returns 1 if the path is the root directory, 2 if it's a known file,
 * 0 if not found. */
static int
resolve_path(const char *path, const char **out_data, size_t *out_len)
{
    /* "/sys" itself, or "/sys/" — the root directory */
    if (path[0] == '\0' || (path[0] == '/' && path[1] == '\0'))
        return 1;

    if (path[0] == '/')
        path++;

    for (int i = 0; i < SYSFS_NENTRIES; i++) {
        if (!strcmp(path, sysfs_entries[i].name)) {
            *out_data = *sysfs_entries[i].content_ptr;
            *out_len  = *sysfs_entries[i].content_len_ptr;
            return 2;
        }
    }
    return 0;
}

/* ----------------------------------------------------------------
 * Connect functions
 * ---------------------------------------------------------------- */
static int sysfs_open(resmgr_context_t *ctp, io_open_t *msg,
                      void *extra, void *reserved)
{
    const char *data = NULL;
    size_t size = 0;
    int kind;
    struct sysfs_ocb *ocb;

    (void)extra; (void)reserved;
    kind = resolve_path(msg->connect.path, &data, &size);
    if (kind == 0)
        return ENOENT;

    if (!(ocb = ocb_alloc()))
        return ENOMEM;

    if (kind == 1) {
        ocb->mode = S_IFDIR | 0555;
    } else {
        ocb->mode = S_IFREG | 0444;
        ocb->data = data;
        ocb->size = size;
    }
    ocb->pos = 0;

    if (resmgr_open_bind(ctp, ocb, 0) == -1) {
        ocb_free(ocb);
        return errno;
    }
    return EOK;
}

/* ----------------------------------------------------------------
 * IO functions
 * ---------------------------------------------------------------- */
static int sysfs_readdir(resmgr_context_t *ctp, io_read_t *msg, void *handle)
{
    struct sysfs_ocb *ocb = handle;
    struct dirent *dp = (struct dirent *)(void *)msg;
    size_t used = 0;
    size_t max  = msg->i.nbytes;

    while (ocb->pos < SYSFS_NENTRIES) {
        const char *name = sysfs_entries[ocb->pos].name;
        size_t nlen = strlen(name);
        size_t reclen = offsetof(struct dirent, d_name) + nlen + 1;
        reclen = (reclen + 7) & ~(size_t)7;

        if (used + reclen > max)
            break;

        struct dirent *de = (struct dirent *)((char *)dp + used);
        de->d_ino     = (ino_t)(ocb->pos + 1);
        de->d_reclen  = (_Uint16t)reclen;
        de->d_namelen = (_Uint16t)nlen;
        memcpy(de->d_name, name, nlen + 1);

        used += reclen;
        ocb->pos++;
    }

    _IO_SET_READ_NBYTES(ctp, used);
    if (used > 0) {
        SETIOV(ctp->iov, dp, used);
        return _RESMGR_NPARTS(1);
    }
    return EOK;
}

static int sysfs_read(resmgr_context_t *ctp, io_read_t *msg, void *handle)
{
    struct sysfs_ocb *ocb = handle;
    size_t nbytes;
    size_t avail;

    if (!ocb)
        return EBADF;

    if (S_ISDIR(ocb->mode))
        return sysfs_readdir(ctp, msg, handle);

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

    if (ocb->pos >= (off_t)ocb->size) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    nbytes = msg->i.nbytes;
    avail  = (size_t)((off_t)ocb->size - ocb->pos);
    if (nbytes > avail)
        nbytes = avail;

    SETIOV(ctp->iov, (void *)(ocb->data + ocb->pos), nbytes);
    ocb->pos += (off_t)nbytes;

    _IO_SET_READ_NBYTES(ctp, nbytes);
    return _RESMGR_NPARTS(1);
}

static int sysfs_stat(resmgr_context_t *ctp, io_stat_t *msg, void *handle)
{
    struct sysfs_ocb *ocb = handle;

    if (!ocb)
        return EBADF;

    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.st_mode  = ocb->mode;
    msg->o.st_size  = (off_t)ocb->size;
    msg->o.st_nlink = 1;
    msg->o.st_dev   = (ctp->info.srcnd << ND_NODE_BITS) | path_devno;
    msg->o.st_rdev  = (ctp->info.srcnd << ND_NODE_BITS) | sysfs_devno;
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

static int sysfs_lseek(resmgr_context_t *ctp, io_lseek_t *msg, void *handle)
{
    struct sysfs_ocb *ocb = handle;
    off_t newpos;

    if (!ocb)
        return EBADF;

    switch (msg->i.whence) {
    case SEEK_SET: newpos = (off_t)msg->i.offset;                  break;
    case SEEK_CUR: newpos = ocb->pos + (off_t)msg->i.offset;       break;
    case SEEK_END: newpos = (off_t)ocb->size + (off_t)msg->i.offset; break;
    default:       return EINVAL;
    }
    if (newpos < 0)
        return EINVAL;

    ocb->pos = newpos;
    if (ctp->rcvid == 0)
        return EOK;

    msg->o = (uint64_t)ocb->pos;
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

static int sysfs_close_ocb(resmgr_context_t *ctp, void *reserved, void *handle)
{
    (void)ctp; (void)reserved;
    if (handle)
        ocb_free(handle);
    return EOK;
}

static int sysfs_devctl(resmgr_context_t *ctp, io_devctl_t *msg, void *handle)
{
    (void)handle;

    if (msg->i.dcmd == DCMD_ALL_SETFLAGS)
        return EOK;

    if (msg->i.dcmd == DCMD_ALL_GETMOUNTFLAGS) {
        int flags = _MOUNT_READONLY | _MOUNT_NOEXEC;
        memset(&msg->o, 0, sizeof(msg->o));
        msg->o.ret_val = EOK;
        msg->o.nbytes  = sizeof(flags);
        memcpy(&msg->o + 1, &flags, sizeof(flags));
        return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o) + sizeof(flags));
    }
    return ENOSYS;
}

static const resmgr_io_funcs_t sysfs_io_funcs = {
    _RESMGR_IO_NFUNCS,
    sysfs_read,         /* read     */
    0,                  /* write    */
    sysfs_close_ocb,    /* close_ocb */
    sysfs_stat,         /* stat     */
    0,                  /* notify   */
    sysfs_devctl,       /* devctl   */
    0,                  /* unblock  */
    0,                  /* pathconf */
    sysfs_lseek,        /* lseek    */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static const resmgr_connect_funcs_t sysfs_connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    sysfs_open,
};

int sysfs_init(void)
{
    resmgr_attr_t rattr;
    const char *cmd;
    int n;

    /* Pull cmdline out of syspage and tack on a trailing newline so
     * `cat /sys/cmdline` looks right at the shell.  The kernel populates
     * it in set_syspage_cmdline() during startup. */
    cmd = SYSPAGE_ENTRY(cmdline)->data;
    n = snprintf(sysfs_cmdline, sizeof(sysfs_cmdline), "%s\n", cmd);
    if (n < 0 || n >= (int)sizeof(sysfs_cmdline))
        n = 0;
    sysfs_cmdline_ptr = sysfs_cmdline;
    sysfs_cmdline_len = (size_t)n;

    /* Materialise the version string. */
    n = snprintf(sysfs_version, sizeof(sysfs_version), "%s %s\n",
                 QRV_VERSION_STRING, QRV_BUILD_DATE);
    if (n < 0 || n >= (int)sizeof(sysfs_version))
        n = 0;
    sysfs_version_ptr = sysfs_version;
    sysfs_version_len = (size_t)n;

    /* And the FDT /compatible string from the syspage. */
    {
        const char *board = SYSPAGE_ENTRY(board)->data;
        n = snprintf(sysfs_board, sizeof(sysfs_board), "%s\n",
                     (board && *board) ? board : "unknown");
        if (n < 0 || n >= (int)sizeof(sysfs_board))
            n = 0;
        sysfs_board_ptr = sysfs_board;
        sysfs_board_len = (size_t)n;
    }

    memset(&rattr, 0, sizeof(rattr));
    if (resmgr_attach(dpp, &rattr, "/sys", 0, _RESMGR_FLAG_DIR,
                      &sysfs_connect_funcs, &sysfs_io_funcs, 0) == -1) {
        kprintf("sysfs: resmgr_attach failed\n");
        return -1;
    }

    rsrcdbmgr_proc_devno("sys", &sysfs_devno, -1, 0);
    return 0;
}
