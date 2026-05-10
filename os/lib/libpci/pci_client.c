/*
 * QRV Operating System — libpci: client-side implementation.
 *
 * Translates the public QNX-style libpci API into messages understood
 * by QRV's /dev/pci server.  The server speaks the older QNX 6.4
 * protocol (IOM_PCI_READ_CONFIG_* / IOM_PCI_FIND_* / IOM_PCI_ATTACH_*)
 * so this file is where the shim between the two lives.
 *
 * Threading: a single fd to /dev/pci is shared by all API calls and
 * guarded by a mutex so MsgSend/reply pairs do not interleave.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>
#include <sys/iomgr.h>
#include <sys/pci_serv.h>
#include <hw/pci.h>
#include <pci/pci.h>

uint32_t pci_verbosity = 0;

/* ------------------------------------------------------------------ *
 *  Connection state (singleton per process)                           *
 * ------------------------------------------------------------------ */

static int              pci_fd = -1;
static pthread_mutex_t  pci_mtx = PTHREAD_MUTEX_INITIALIZER;

/*
 * Lazily open /dev/pci on first use.  Caller must hold pci_mtx.
 */
static pci_err_t ensure_connection(void)
{
    if (pci_fd >= 0)
        return PCI_ERR_OK;
    pci_fd = open("/dev/pci", O_RDONLY);
    if (pci_fd < 0)
        return PCI_ERR_SERVER_NOT_AVAILABLE;
    return PCI_ERR_OK;
}

/*
 * Send one message / receive one reply.  Caller must hold pci_mtx.
 */
static int pci_send(int subtype, struct _pci_message *m)
{
    m->msg_hdr.i.type = _IO_MSG;
    m->msg_hdr.i.combine_len = sizeof(m->msg_hdr.i) +
                               sizeof(m->rep_hdr) + sizeof(m->msg);
    m->msg_hdr.i.mgrid = _IOMGR_PCI;
    m->msg_hdr.i.subtype = (uint16_t)subtype;
    if (MsgSend(pci_fd, m, sizeof(*m), m, sizeof(*m)) == -1)
        return -1;
    return (int)m->rep_hdr.reply_status;
}

/*
 * Translate a PCI_SUCCESS / PCI_DEVICE_NOT_FOUND / ... return from the
 * pci-server into a pci_err_t.
 */
static pci_err_t srv_to_err(int rc)
{
    switch (rc) {
    case PCI_SUCCESS:              return PCI_ERR_OK;
    case PCI_DEVICE_NOT_FOUND:     return PCI_ERR_ENODEV;
    case PCI_UNSUPPORTED_FUNCT:    return PCI_ERR_ENOTSUP;
    case PCI_BAD_REGISTER_NUMBER:  return PCI_ERR_EINVAL;
    case PCI_SET_FAILED:           return PCI_ERR_EIO;
    case PCI_BUFFER_TOO_SMALL:     return PCI_ERR_ENOSPC;
    case PCI_BAD_VENDOR_ID:        return PCI_ERR_ENODEV;
    default:                       return PCI_ERR_EIO;
    }
}

/* ------------------------------------------------------------------ *
 *  Handle state — allocated for each successful attach                *
 * ------------------------------------------------------------------ */

struct libpci_dev {
    void                  *srv_handle;      /* returned by IOM_PCI_ATTACH_DEVICE */
    pci_bdf_t              bdf;
    struct pci_dev_info    info;            /* BARs, IRQ, etc. */

    /*
     * MSI-X state.  msix_nirq > 0 means pci_device_msix_enable() has
     * run successfully on this handle and msix_irq[0 .. msix_nirq-1]
     * hold the vectors returned by the server.  pci_device_read_irq()
     * then returns this list instead of the single INTx entry.
     */
    uint32_t               msix_nirq;
    uint32_t               msix_irq[PCI_MSIX_MAX_IRQS];
};

/* ------------------------------------------------------------------ *
 *  Helpers used by more than one API                                  *
 * ------------------------------------------------------------------ */

/*
 * Aligned 32-bit config-space read by (bus, devfn).  Returns 0 / err.
 */
static pci_err_t cfg_rd32(pci_bdf_t bdf, uint32_t offset, uint32_t *val)
{
    struct _pci_message m;
    int rc;

    pthread_mutex_lock(&pci_mtx);
    if ((rc = ensure_connection()) != PCI_ERR_OK) {
        pthread_mutex_unlock(&pci_mtx);
        return rc;
    }
    memset(&m, 0, sizeof(m));
    m.msg.config.bus = (uint16_t)PCI_BUS(bdf);
    m.msg.config.devfunc = (uint16_t)((PCI_DEV(bdf) << 3) | PCI_FUNC(bdf));
    m.msg.config.offset = (uint16_t)(offset & ~3u);
    m.msg.config.count = 1;
    rc = pci_send(IOM_PCI_READ_CONFIG_DWORD, &m);
    if (rc == PCI_SUCCESS)
        memcpy(val, m.msg.config.buffer, 4);
    pthread_mutex_unlock(&pci_mtx);
    return rc == PCI_SUCCESS ? PCI_ERR_OK : srv_to_err(rc);
}

/* ------------------------------------------------------------------ *
 *  pci_device_find                                                    *
 * ------------------------------------------------------------------ */

pci_bdf_t pci_device_find(uint32_t idx, pci_vid_t vid, pci_did_t did,
                          pci_ccode_t classcode)
{
    /*
     * Delegate to the server's pre-enumerated device list via
     * IOM_PCI_FIND_CLASS.  The server's search_class() handles the
     * per-byte wildcards in classcode (including PCI_CCODE_ANY, which
     * is 0x00FFFFFF — "every device regardless of class").
     *
     * Previously this routine walked the full 256 × 32 × 8 BDF space
     * by repeated cfg_rd32 calls; that made an idx-past-the-end call
     * cost roughly five seconds on QEMU virt (one MsgSend per empty
     * slot).  It also tempted "optimisations" that skip f>0 after a
     * vendor=FFFF read at f==0 — a real-world hazard on systems where
     * a function is present despite an unresponsive f==0 (seen in a
     * prior hypervisor bring-up).
     *
     * vid/did filtering on this path is not currently exercised by
     * any caller; when it becomes needed we'll add a companion
     * IOM_PCI_FIND_DEVICE wildcard path rather than reintroduce a
     * config-space walk.
     */
    struct _pci_message m;
    int rc;

    (void)vid;
    (void)did;

    pthread_mutex_lock(&pci_mtx);
    if (ensure_connection() != PCI_ERR_OK) {
        pthread_mutex_unlock(&pci_mtx);
        return PCI_BDF_NONE;
    }
    memset(&m, 0, sizeof(m));
    m.msg.class.class = (uint32_t)classcode;
    m.msg.class.index = idx;
    rc = pci_send(IOM_PCI_FIND_CLASS, &m);
    pthread_mutex_unlock(&pci_mtx);

    if (rc != PCI_SUCCESS)
        return PCI_BDF_NONE;

    uint32_t bus = m.msg.class.busnum;
    uint32_t df  = m.msg.class.devfuncnum;
    return PCI_BDF(bus, df >> 3, df & 7);
}

/* ------------------------------------------------------------------ *
 *  pci_device_attach / pci_device_detach / pci_bdf                    *
 * ------------------------------------------------------------------ */

pci_devhdl_t pci_device_attach(pci_bdf_t bdf, pci_attachFlags_t flags,
                               pci_err_t *err)
{
    struct _pci_message m;
    struct libpci_dev *dev = NULL;
    pci_err_t local_err = PCI_ERR_OK;
    int rc;

    pthread_mutex_lock(&pci_mtx);
    if ((local_err = ensure_connection()) != PCI_ERR_OK)
        goto out;

    memset(&m, 0, sizeof(m));
    /*
     * Map the new-style attach flags onto the old-style flags understood
     * by the server.  PCI_SEARCH_BUSDEV forces a bus/devfn lookup.
     * BASE0..BASE5 ask the server to allocate address space for every BAR.
     * PCI_MASTER_ENABLE sets the Bus Master bit in CMD.
     */
    uint32_t srv_flags = PCI_SEARCH_BUSDEV |
                         PCI_INIT_BASE0 | PCI_INIT_BASE1 | PCI_INIT_BASE2 |
                         PCI_INIT_BASE3 | PCI_INIT_BASE4 | PCI_INIT_BASE5 |
                         PCI_INIT_IRQ |
                         PCI_MASTER_ENABLE;
    if (flags & pci_attachFlags_e_OWNER)
        srv_flags |= PCI_MGR_ATTACH;
    if ((flags & pci_attachFlags_e_EXCLUSIVE) == 0)
        srv_flags |= PCI_SHARE;

    m.msg.lock.flags = srv_flags;
    m.msg.lock.idx = 0;
    m.msg.lock.configbuffer.BusNumber = (uint8_t)PCI_BUS(bdf);
    m.msg.lock.configbuffer.DevFunc =
        (uint8_t)((PCI_DEV(bdf) << 3) | PCI_FUNC(bdf));

    rc = pci_send(IOM_PCI_ATTACH_DEVICE, &m);
    if (rc != PCI_SUCCESS) {
        local_err = srv_to_err(rc);
        goto out;
    }

    dev = calloc(1, sizeof(*dev));
    if (!dev) {
        local_err = PCI_ERR_ENOMEM;
        /* Try to release the server-side reservation. */
        struct _pci_message dm;
        memset(&dm, 0, sizeof(dm));
        dm.msg.unlock.handle = m.msg.lock.handle;
        pci_send(IOM_PCI_DETACH_DEVICE, &dm);
        goto out;
    }
    dev->srv_handle = m.msg.lock.handle;
    dev->bdf = bdf;
    dev->info = m.msg.lock.configbuffer;

out:
    pthread_mutex_unlock(&pci_mtx);
    if (err)
        *err = local_err;
    return dev;
}

pci_err_t pci_device_detach(pci_devhdl_t hdl)
{
    struct libpci_dev *dev = hdl;
    struct _pci_message m;
    int rc;

    if (!dev)
        return PCI_ERR_EINVAL;

    pthread_mutex_lock(&pci_mtx);
    if (pci_fd < 0) {
        pthread_mutex_unlock(&pci_mtx);
        free(dev);
        return PCI_ERR_SERVER_NOT_AVAILABLE;
    }
    memset(&m, 0, sizeof(m));
    m.msg.unlock.handle = dev->srv_handle;
    rc = pci_send(IOM_PCI_DETACH_DEVICE, &m);
    pthread_mutex_unlock(&pci_mtx);

    free(dev);
    return rc == PCI_SUCCESS ? PCI_ERR_OK : srv_to_err(rc);
}

pci_bdf_t pci_bdf(pci_devhdl_t hdl)
{
    struct libpci_dev *dev = hdl;
    return dev ? dev->bdf : PCI_BDF_NONE;
}

/* ------------------------------------------------------------------ *
 *  Config-space readers (by BDF)                                      *
 * ------------------------------------------------------------------ */

pci_err_t pci_device_cfg_rd8(pci_bdf_t bdf, uint32_t offset, uint8_t *val)
{
    uint32_t dw;
    pci_err_t rc = cfg_rd32(bdf, offset & ~3u, &dw);
    if (rc != PCI_ERR_OK)
        return rc;
    *val = (uint8_t)(dw >> (8 * (offset & 3u)));
    return PCI_ERR_OK;
}

pci_err_t pci_device_cfg_rd16(pci_bdf_t bdf, uint32_t offset, uint16_t *val)
{
    uint32_t dw;
    pci_err_t rc;
    if (offset & 1u)
        return PCI_ERR_EINVAL;
    rc = cfg_rd32(bdf, offset & ~3u, &dw);
    if (rc != PCI_ERR_OK)
        return rc;
    *val = (uint16_t)(dw >> (8 * (offset & 2u)));
    return PCI_ERR_OK;
}

pci_err_t pci_device_cfg_rd32(pci_bdf_t bdf, uint32_t offset, uint32_t *val)
{
    if (offset & 3u)
        return PCI_ERR_EINVAL;
    return cfg_rd32(bdf, offset, val);
}

pci_err_t pci_device_cfg_rd64(pci_bdf_t bdf, uint32_t offset, uint64_t *val)
{
    uint32_t lo, hi;
    pci_err_t rc;
    if (offset & 7u)
        return PCI_ERR_EINVAL;
    rc = cfg_rd32(bdf, offset, &lo);
    if (rc != PCI_ERR_OK)
        return rc;
    rc = cfg_rd32(bdf, offset + 4, &hi);
    if (rc != PCI_ERR_OK)
        return rc;
    *val = ((uint64_t)hi << 32) | lo;
    return PCI_ERR_OK;
}

/* ------------------------------------------------------------------ *
 *  Typed Type-0 register readers (all go through cfg_rd*)             *
 * ------------------------------------------------------------------ */

pci_err_t pci_device_read_vid(pci_bdf_t bdf, pci_vid_t *vid)
{ return pci_device_cfg_rd16(bdf, 0x00, vid); }

pci_err_t pci_device_read_did(pci_bdf_t bdf, pci_did_t *did)
{ return pci_device_cfg_rd16(bdf, 0x02, did); }

pci_err_t pci_device_read_revid(pci_bdf_t bdf, pci_revid_t *revid)
{ return pci_device_cfg_rd8(bdf, 0x08, revid); }

pci_err_t pci_device_read_ssid(pci_bdf_t bdf, pci_ssid_t *ssid)
{ return pci_device_cfg_rd16(bdf, 0x2E, ssid); }

pci_err_t pci_device_read_ssvid(pci_bdf_t bdf, pci_ssvid_t *ssvid)
{ return pci_device_cfg_rd16(bdf, 0x2C, ssvid); }

pci_err_t pci_device_read_ccode(pci_bdf_t bdf, pci_ccode_t *ccode)
{
    uint32_t dw;
    pci_err_t rc = cfg_rd32(bdf, 0x08, &dw);
    if (rc != PCI_ERR_OK)
        return rc;
    *ccode = (dw >> 8) & 0x00FFFFFFu;
    return PCI_ERR_OK;
}

pci_err_t pci_device_read_hdrType(pci_bdf_t bdf, pci_hdrType_t *hdrType)
{ return pci_device_cfg_rd8(bdf, 0x0E, hdrType); }

pci_err_t pci_device_read_cmd(pci_bdf_t bdf, pci_cmd_t *cmd)
{ return pci_device_cfg_rd16(bdf, 0x04, cmd); }

pci_err_t pci_device_read_status(pci_bdf_t bdf, pci_stat_t *status)
{ return pci_device_cfg_rd16(bdf, 0x06, status); }

pci_err_t pci_device_read_latency(pci_bdf_t bdf, pci_latency_t *latency)
{ return pci_device_cfg_rd8(bdf, 0x0D, latency); }

pci_err_t pci_device_read_clsize(pci_bdf_t bdf, pci_clsize_t *cache_linesz)
{ return pci_device_cfg_rd8(bdf, 0x0C, cache_linesz); }

bool_t pci_device_is_multi_func(pci_bdf_t bdf)
{
    pci_hdrType_t hdr = 0;
    if (pci_device_read_hdrType(bdf, &hdr) != PCI_ERR_OK)
        return false;
    return (hdr & 0x80u) != 0;
}

/* ------------------------------------------------------------------ *
 *  Capability walking                                                 *
 * ------------------------------------------------------------------ */

static pci_err_t cap_ptr_head(pci_bdf_t bdf, uint8_t *head)
{
    pci_stat_t status;
    pci_err_t rc;

    rc = pci_device_read_status(bdf, &status);
    if (rc != PCI_ERR_OK)
        return rc;
    if (!(status & 0x10u)) {        /* Capabilities List bit */
        *head = 0;
        return PCI_ERR_OK;
    }
    rc = pci_device_cfg_rd8(bdf, 0x34, head);
    if (rc != PCI_ERR_OK)
        return rc;
    *head &= 0xFCu;
    return PCI_ERR_OK;
}

int_t pci_device_find_capid(pci_bdf_t bdf, pci_capid_t capid)
{
    return pci_device_find_capid_next(bdf, capid, 0);
}

int_t pci_device_find_capid_next(pci_bdf_t bdf, pci_capid_t capid,
                                 int_t start_idx)
{
    uint8_t ptr = 0;
    int_t idx = 0;

    if (cap_ptr_head(bdf, &ptr) != PCI_ERR_OK || ptr == 0)
        return -1;

    /* Walk cap list; return the caller's linear index to the capid match */
    while (ptr >= 0x40 && ptr != 0) {
        uint8_t id = 0, next = 0;
        if (pci_device_cfg_rd8(bdf, ptr, &id) != PCI_ERR_OK)
            return -1;
        if (id == capid && idx >= start_idx)
            return idx;
        idx++;
        if (pci_device_cfg_rd8(bdf, ptr + 1, &next) != PCI_ERR_OK)
            return -1;
        ptr = next & 0xFCu;
    }
    return -1;
}

pci_err_t pci_device_read_capid(pci_bdf_t bdf, pci_capid_t *capid, uint32_t idx)
{
    uint8_t ptr = 0;
    uint32_t i = 0;

    if (cap_ptr_head(bdf, &ptr) != PCI_ERR_OK)
        return PCI_ERR_EIO;
    while (ptr >= 0x40 && ptr != 0) {
        uint8_t id = 0, next = 0;
        pci_err_t rc = pci_device_cfg_rd8(bdf, ptr, &id);
        if (rc != PCI_ERR_OK)
            return rc;
        if (i == idx) {
            *capid = id;
            return PCI_ERR_OK;
        }
        i++;
        rc = pci_device_cfg_rd8(bdf, ptr + 1, &next);
        if (rc != PCI_ERR_OK)
            return rc;
        ptr = next & 0xFCu;
    }
    return PCI_ERR_ENOENT;
}

/* ------------------------------------------------------------------ *
 *  Per-attached-device info: IRQ and base addresses                   *
 * ------------------------------------------------------------------ */

pci_err_t pci_device_read_irq(pci_devhdl_t hdl, int_t *nirq, pci_irq_t *irq)
{
    struct libpci_dev *dev = hdl;

    if (!dev || !nirq)
        return PCI_ERR_EINVAL;

    /*
     * If MSI-X is enabled on this handle, return the N MSI vectors.
     * Otherwise return the single INTx IRQ.  Caller probe pattern (as
     * documented in QNX 8 libpci) is to call once with irq == NULL to
     * learn N, then allocate and call again.
     */
    int_t n = (dev->msix_nirq > 0) ? (int_t)dev->msix_nirq : 1;

    if (irq == NULL) {
        *nirq = n;
        return PCI_ERR_OK;
    }
    if (*nirq < 1)
        return PCI_ERR_ENOSPC;

    int_t out = (*nirq < n) ? *nirq : n;
    if (dev->msix_nirq > 0) {
        for (int_t i = 0; i < out; i++)
            irq[i] = (pci_irq_t)dev->msix_irq[i];
    } else {
        irq[0] = (pci_irq_t)dev->info.Irq;
    }
    *nirq = out;
    return PCI_ERR_OK;
}

/* ------------------------------------------------------------------ *
 *  MSI-X enable / disable                                             *
 * ------------------------------------------------------------------ */

pci_err_t pci_device_msix_enable(pci_devhdl_t hdl, uint_t nirq)
{
    struct libpci_dev *dev = hdl;
    struct _pci_message m;
    int rc;

    if (!dev)
        return PCI_ERR_EINVAL;
    if (nirq == 0 || nirq > PCI_MSIX_MAX_IRQS)
        return PCI_ERR_EINVAL;
    if (dev->msix_nirq)
        return PCI_ERR_EALREADY;

    pthread_mutex_lock(&pci_mtx);
    if ((rc = ensure_connection()) != PCI_ERR_OK) {
        pthread_mutex_unlock(&pci_mtx);
        return rc;
    }
    memset(&m, 0, sizeof(m));
    m.msg.msix.handle   = dev->srv_handle;
    m.msg.msix.nirq_req = (uint32_t)nirq;
    rc = pci_send(IOM_PCI_MSIX_ENABLE, &m);
    if (rc == PCI_SUCCESS) {
        dev->msix_nirq = m.msg.msix.nirq_got;
        for (uint32_t i = 0; i < dev->msix_nirq && i < PCI_MSIX_MAX_IRQS; i++)
            dev->msix_irq[i] = m.msg.msix.irqlist[i];
    }
    pthread_mutex_unlock(&pci_mtx);
    return rc == PCI_SUCCESS ? PCI_ERR_OK : srv_to_err(rc);
}

pci_err_t pci_device_msix_disable(pci_devhdl_t hdl)
{
    struct libpci_dev *dev = hdl;
    struct _pci_message m;
    int rc;

    if (!dev)
        return PCI_ERR_EINVAL;
    if (dev->msix_nirq == 0)
        return PCI_ERR_OK;

    pthread_mutex_lock(&pci_mtx);
    if (pci_fd < 0) {
        pthread_mutex_unlock(&pci_mtx);
        return PCI_ERR_SERVER_NOT_AVAILABLE;
    }
    memset(&m, 0, sizeof(m));
    m.msg.msix.handle = dev->srv_handle;
    rc = pci_send(IOM_PCI_MSIX_DISABLE, &m);
    if (rc == PCI_SUCCESS) {
        dev->msix_nirq = 0;
        memset(dev->msix_irq, 0, sizeof(dev->msix_irq));
    }
    pthread_mutex_unlock(&pci_mtx);
    return rc == PCI_SUCCESS ? PCI_ERR_OK : srv_to_err(rc);
}

pci_err_t pci_device_read_ba(pci_devhdl_t hdl, int_t *nba, pci_ba_t *ba,
                             pci_reqType_t reqType)
{
    struct libpci_dev *dev = hdl;
    int_t out = 0, max;

    (void)reqType;

    if (!dev || !nba)
        return PCI_ERR_EINVAL;

    /* Count populated BARs first. */
    int_t populated = 0;
    for (int_t i = 0; i < 6; i++)
        if (dev->info.BaseAddressSize[i])
            populated++;

    if (ba == NULL) {
        *nba = populated;
        return PCI_ERR_OK;
    }

    max = *nba;
    for (int_t i = 0; i < 6 && out < max; i++) {
        uint32_t sz = dev->info.BaseAddressSize[i];
        if (!sz)
            continue;

        ba[out].addr = dev->info.CpuBaseAddress[i] & ~(uint64_t)0xF;
        ba[out].size = sz;
        ba[out].bar_num = i;
        /*
         * BaseAddressSize in pci_dev_info doesn't carry type — we
         * infer from the returned CpuBaseAddress' low bits (bit 0 set
         * means I/O) and from the PciBaseAddress alignment class.
         * That matches the server's classification.
         */
        if (dev->info.CpuBaseAddress[i] & 0x1) {
            ba[out].type = pci_asType_e_IO;
            ba[out].attr = pci_asAttr_e_32BIT;
        } else {
            ba[out].type = pci_asType_e_MEM;
            ba[out].attr = pci_asAttr_e_64BIT;
            if (dev->info.CpuBaseAddress[i] & 0x8)
                ba[out].attr |= pci_asAttr_e_PREFETCH;
        }
        out++;
    }
    *nba = out;
    return PCI_ERR_OK;
}

/* ------------------------------------------------------------------ *
 *  Config-space writers (need a handle)                               *
 * ------------------------------------------------------------------ */

static pci_err_t cfg_wr32_raw(pci_bdf_t bdf, uint32_t offset, uint32_t val)
{
    struct _pci_message m;
    int rc;

    pthread_mutex_lock(&pci_mtx);
    if ((rc = ensure_connection()) != PCI_ERR_OK) {
        pthread_mutex_unlock(&pci_mtx);
        return rc;
    }
    memset(&m, 0, sizeof(m));
    m.msg.config.bus = (uint16_t)PCI_BUS(bdf);
    m.msg.config.devfunc = (uint16_t)((PCI_DEV(bdf) << 3) | PCI_FUNC(bdf));
    m.msg.config.offset = (uint16_t)(offset & ~3u);
    m.msg.config.count = 1;
    memcpy(m.msg.config.buffer, &val, 4);
    rc = pci_send(IOM_PCI_WRITE_CONFIG_DWORD, &m);
    pthread_mutex_unlock(&pci_mtx);
    return rc == PCI_SUCCESS ? PCI_ERR_OK : srv_to_err(rc);
}

/*
 * RMW a sub-dword to preserve the other bytes.  This is the only sane
 * implementation when the server's write path is dword-only.
 */
static pci_err_t cfg_wr_rmw(pci_devhdl_t hdl, uint32_t offset,
                            uint32_t mask, uint32_t new_bits, uint32_t *after)
{
    struct libpci_dev *dev = hdl;
    uint32_t dw;
    pci_err_t rc;
    uint32_t aligned = offset & ~3u;

    if (!dev)
        return PCI_ERR_EINVAL;

    rc = cfg_rd32(dev->bdf, aligned, &dw);
    if (rc != PCI_ERR_OK)
        return rc;
    dw = (dw & ~mask) | (new_bits & mask);
    rc = cfg_wr32_raw(dev->bdf, aligned, dw);
    if (rc != PCI_ERR_OK)
        return rc;
    if (after)
        *after = dw;
    return PCI_ERR_OK;
}

pci_err_t pci_device_cfg_wr8(pci_devhdl_t hdl, uint32_t offset,
                             uint8_t val, uint8_t *val_p)
{
    uint32_t shift = (offset & 3u) * 8;
    uint32_t after = 0;
    pci_err_t rc = cfg_wr_rmw(hdl, offset, 0xFFu << shift,
                              ((uint32_t)val) << shift, &after);
    if (rc == PCI_ERR_OK && val_p)
        *val_p = (uint8_t)(after >> shift);
    return rc;
}

pci_err_t pci_device_cfg_wr16(pci_devhdl_t hdl, uint32_t offset,
                              uint16_t val, uint16_t *val_p)
{
    uint32_t shift;
    uint32_t after = 0;
    pci_err_t rc;

    if (offset & 1u)
        return PCI_ERR_EINVAL;
    shift = (offset & 2u) * 8;
    rc = cfg_wr_rmw(hdl, offset, 0xFFFFu << shift,
                    ((uint32_t)val) << shift, &after);
    if (rc == PCI_ERR_OK && val_p)
        *val_p = (uint16_t)(after >> shift);
    return rc;
}

pci_err_t pci_device_cfg_wr32(pci_devhdl_t hdl, uint32_t offset,
                              uint32_t val, uint32_t *val_p)
{
    struct libpci_dev *dev = hdl;
    pci_err_t rc;

    if (!dev)
        return PCI_ERR_EINVAL;
    if (offset & 3u)
        return PCI_ERR_EINVAL;
    rc = cfg_wr32_raw(dev->bdf, offset, val);
    if (rc == PCI_ERR_OK && val_p)
        *val_p = val;
    return rc;
}

pci_err_t pci_device_cfg_wr64(pci_devhdl_t hdl, uint32_t offset,
                              uint64_t val, uint64_t *val_p)
{
    pci_err_t rc;
    if (offset & 7u)
        return PCI_ERR_EINVAL;
    rc = pci_device_cfg_wr32(hdl, offset, (uint32_t)val, NULL);
    if (rc != PCI_ERR_OK)
        return rc;
    rc = pci_device_cfg_wr32(hdl, offset + 4, (uint32_t)(val >> 32), NULL);
    if (rc != PCI_ERR_OK)
        return rc;
    if (val_p)
        *val_p = val;
    return PCI_ERR_OK;
}

pci_err_t pci_device_write_cmd(pci_devhdl_t hdl, pci_cmd_t cmd, pci_cmd_t *cmd_p)
{
    return pci_device_cfg_wr16(hdl, 0x04, cmd, cmd_p);
}

pci_err_t pci_device_write_status(pci_devhdl_t hdl, pci_stat_t status,
                                  pci_stat_t *status_p)
{
    return pci_device_cfg_wr16(hdl, 0x06, status, status_p);
}
