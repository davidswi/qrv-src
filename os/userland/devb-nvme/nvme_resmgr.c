/*
 * QRV Operating System — devb-nvme: /dev/nvme0n1 plus GPT-partition
 * resource-manager surface.  Phase 3d + 3e of the v0.24 plan.
 *
 * Each registered path — the whole namespace and every GPT partition —
 * gets its own nvme_region_t (an iofunc_attr_t subclass) carrying its
 * own starting LBA and length.  Handlers recover the region from the
 * OCB's attr pointer and clip reads to its LBA range, so partition
 * nodes cannot read outside their own boundaries.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/procmgr.h>
#include <devctl/dcmd_all.h>

#include <libgpt.h>
#include "nvme.h"

/* ---- per-region state (subclass of iofunc_attr_t) --------------- */

/*
 * iofunc_attr_t MUST be the first field: resmgr_attach stores a
 * pointer to this struct as the "handle", and iofunc_open_default
 * later casts it back to iofunc_attr_t* when binding the OCB.
 */
typedef struct {
    iofunc_attr_t attr;
    uint32_t      nsid;
    uint64_t      start_lba;
    uint64_t      nlba;
    uint64_t      size_bytes;
    char          path[32];
} nvme_region_t;

#define NVME_MAX_REGIONS   (1 + 16)     /* whole-NS + up to 16 partitions */

static nvme_region_t regions[NVME_MAX_REGIONS];
static unsigned      n_regions;

/* ---- driver-scope state ----------------------------------------- */

static nvme_ctrl_t *g_ctrl;

/* Single page used both as the per-request DMA bounce for io_read and,
 * during init, as the GPT parser's LBA scratch buffer.  The init path
 * runs before the dispatch loop, so there's no collision. */
static uint8_t     *g_bounce;

/* ---- handlers --------------------------------------------------- */

static int nvme_open(resmgr_context_t *ctp, io_open_t *msg,
                     iofunc_attr_t *attr, void *extra)
{
    /*
     * The client's POSIX access mode has already been converted to the
     * internal _IO_FLAG_RD / _IO_FLAG_WR bits by libc's _connect_ctrl
     * before the message reaches us — so "read-only" here means "no
     * _IO_FLAG_WR", not "ioflag == O_RDONLY".
     */
    if (msg->connect.ioflag & _IO_FLAG_WR)
        return EROFS;
    return iofunc_open_default(ctp, msg, attr, extra);
}

static int nvme_read(resmgr_context_t *ctp, io_read_t *msg,
                     iofunc_ocb_t *ocb)
{
    nvme_region_t *rg = (nvme_region_t *)ocb->attr;
    size_t nbytes = (size_t)msg->i.nbytes;

    if (nbytes == 0)
        return _RESMGR_NPARTS(0);
    if (nbytes > 4096)
        nbytes = 4096;

    uint64_t off = (uint64_t)ocb->offset;
    if (off >= rg->size_bytes)
        return _RESMGR_NPARTS(0);
    if (off + nbytes > rg->size_bytes)
        nbytes = (size_t)(rg->size_bytes - off);

    uint64_t lba_size  = g_ctrl->ns_lba_size;
    uint64_t first_lba = rg->start_lba + off / lba_size;
    uint64_t last_lba  = rg->start_lba + (off + nbytes - 1) / lba_size;
    uint64_t nlba      = last_lba - first_lba + 1;
    unsigned head_skip = (unsigned)(off % lba_size);
    size_t   dma_bytes = (size_t)(nlba * lba_size);

    if (dma_bytes > 4096)
        return EIO;

    if (nvme_cmd_read(g_ctrl, rg->nsid, first_lba,
                      (uint16_t)nlba, g_bounce) != 0)
        return EIO;

    MsgReply(ctp->rcvid, (int)nbytes, g_bounce + head_skip, (int)nbytes);
    ocb->offset += (off_t)nbytes;
    return _RESMGR_NOREPLY;
}

static int nvme_write(resmgr_context_t *ctp, io_write_t *msg,
                      iofunc_ocb_t *ocb)
{
    (void)ctp; (void)msg; (void)ocb;
    return EROFS;
}

static int nvme_lseek(resmgr_context_t *ctp, io_lseek_t *msg,
                      iofunc_ocb_t *ocb)
{
    return iofunc_lseek_default(ctp, msg, ocb);
}

static int nvme_stat(resmgr_context_t *ctp, io_stat_t *msg,
                     iofunc_ocb_t *ocb)
{
    nvme_region_t *rg = (nvme_region_t *)ocb->attr;
    memset(&msg->o, 0, sizeof(msg->o));
    msg->o.st_ino   = 1;
    msg->o.st_size  = (off_t)rg->size_bytes;
    msg->o.st_mode  = 0444 | S_IFBLK;
    msg->o.st_nlink = 1;
    msg->o.st_ctime = msg->o.st_mtime = msg->o.st_atime = time(NULL);
    return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
}

static int nvme_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                       iofunc_ocb_t *ocb)
{
    (void)ctp; (void)ocb;
    switch (msg->i.dcmd) {
    case DCMD_ALL_GETFLAGS:
    case DCMD_ALL_SETFLAGS:
        return EOK;
    default:
        return ENOSYS;
    }
}

/* ---- libgpt read callback --------------------------------------- *
 *
 * libgpt asks for up to ~32 LBAs in one call (the partition-entry
 * array).  Our nvme_cmd_read is single-PRP-page, so we loop at up to
 * (page_size / lba_size) LBAs per call, bouncing through g_bounce.
 */
static ssize_t gpt_read_cb(void *ctx, uint64_t lba, void *buf, size_t n_lba)
{
    nvme_ctrl_t *c = ctx;
    uint64_t lba_size = c->ns_lba_size;
    size_t   per_call = 4096 / lba_size;
    uint8_t *dst = buf;
    size_t   done = 0;

    if (per_call == 0)
        return -1;
    while (done < n_lba) {
        size_t want = n_lba - done;
        if (want > per_call)
            want = per_call;
        if (nvme_cmd_read(c, c->ns_nsid, lba + done,
                          (uint16_t)want, g_bounce) != 0)
            return -1;
        memcpy(dst + done * lba_size, g_bounce, want * lba_size);
        done += want;
    }
    return (ssize_t)n_lba;
}

/* ---- region registration helpers -------------------------------- */

static const resmgr_connect_funcs_t connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    nvme_open,
};
static const resmgr_io_funcs_t io_funcs = {
    _RESMGR_IO_NFUNCS,
    nvme_read, nvme_write,
    NULL,           /* close_dup */
    nvme_stat,
    NULL,           /* notify */
    nvme_devctl,
    NULL,           /* unblock */
    NULL,           /* pathconf */
    nvme_lseek,
};

static int register_region(dispatch_t *dpp, uint32_t nsid, uint64_t start_lba,
                           uint64_t nlba, const char *path)
{
    if (n_regions >= NVME_MAX_REGIONS) {
        fprintf(stderr, "devb-nvme: too many regions (max %d)\n",
                NVME_MAX_REGIONS);
        return -1;
    }
    nvme_region_t *rg = &regions[n_regions];
    iofunc_attr_init(&rg->attr, S_IFBLK | 0444, NULL, NULL);
    rg->nsid       = nsid;
    rg->start_lba  = start_lba;
    rg->nlba       = nlba;
    rg->size_bytes = nlba * g_ctrl->ns_lba_size;
    strncpy(rg->path, path, sizeof(rg->path) - 1);
    rg->path[sizeof(rg->path) - 1] = '\0';

    int rc = resmgr_attach(dpp, NULL, rg->path, _FTYPE_ANY, 0,
                           &connect_funcs, &io_funcs, &rg->attr);
    if (rc == -1) {
        fprintf(stderr, "devb-nvme: resmgr_attach(%s) failed: %s\n",
                rg->path, strerror(errno));
        return -1;
    }
    n_regions++;
    return 0;
}

/* ---- ASCII rendering helpers ------------------------------------ */

/* Render a 16-byte GUID in the standard 8-4-4-4-12 mixed-endian form. */
static void guid_to_str(const uint8_t *g, char *out)
{
    snprintf(out, 37,
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        g[3], g[2], g[1], g[0],     /* Data1 little-endian */
        g[5], g[4],                 /* Data2 little-endian */
        g[7], g[6],                 /* Data3 little-endian */
        g[8], g[9],                 /* Data4 big-endian from here */
        g[10], g[11], g[12], g[13], g[14], g[15]);
}

/* ---- entry point ------------------------------------------------ */

int nvme_resmgr_run(nvme_ctrl_t *c, dispatch_t *dpp)
{
    g_ctrl = c;
    n_regions = 0;

    g_bounce = mmap(NULL, 4096,
                    PROT_READ | PROT_WRITE | PROT_NOCACHE,
                    MAP_ANON | MAP_SHARED, NOFD, 0);
    if (g_bounce == MAP_FAILED) {
        fprintf(stderr, "devb-nvme: mmap bounce: %s\n", strerror(errno));
        return -1;
    }

    /* /dev/nvme0n1 — whole namespace. */
    if (register_region(dpp, c->ns_nsid, 0, c->ns_nlba, "/dev/nvme0n1") != 0)
        return -1;

    /* Walk the GPT.  Any failure (no GPT, bad CRC, hybrid MBR, ...)
     * is non-fatal: we still serve /dev/nvme0n1 as a raw device. */
    gpt_table_t gpt;
    int rc = gpt_parse(gpt_read_cb, c, (uint32_t)c->ns_lba_size, &gpt);
    if (rc == GPT_OK) {
        fprintf(stderr, "devb-nvme: GPT OK, %u partition(s)\n", gpt.n_parts);
        for (unsigned i = 0; i < gpt.n_parts && n_regions < NVME_MAX_REGIONS; i++) {
            gpt_part_t *p = &gpt.parts[i];
            uint64_t nlba = p->end_lba - p->start_lba + 1;
            char path[32];
            char tguid[37];
            snprintf(path, sizeof(path), "/dev/nvme0n1p%u", i + 1);
            guid_to_str(p->type_guid, tguid);
            fprintf(stderr,
                    "  p%u: LBA %lu..%lu (%lu MiB) type=%s name=\"%s\"\n",
                    i + 1,
                    (unsigned long)p->start_lba, (unsigned long)p->end_lba,
                    (unsigned long)((nlba * c->ns_lba_size) / (1024*1024)),
                    tguid, p->name);
            if (register_region(dpp, c->ns_nsid, p->start_lba, nlba,
                                path) != 0) {
                gpt_free(&gpt);
                return -1;
            }
        }
        gpt_free(&gpt);
    } else {
        fprintf(stderr, "devb-nvme: no usable GPT (rc=%d) — raw /dev/nvme0n1 only\n",
                rc);
    }

    fprintf(stderr,
            "devb-nvme: ready (%u path(s), first NS %lu MiB %lu B/LBA)\n",
            n_regions,
            (unsigned long)(c->ns_size_bytes / (1024 * 1024)),
            (unsigned long)c->ns_lba_size);

    procmgr_detach(EXIT_SUCCESS);

    dispatch_context_t *dctp = dispatch_context_alloc(dpp);
    if (!dctp) {
        fprintf(stderr, "devb-nvme: dispatch_context_alloc failed\n");
        return -1;
    }
    for (;;) {
        dctp = dispatch_block(dctp);
        if (dctp)
            dispatch_handler(dctp);
    }
    /* NOTREACHED */
}
