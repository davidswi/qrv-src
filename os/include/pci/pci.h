/*
 * QRV Operating System — libpci public API.
 *
 * This header deliberately mirrors QNX 8.0's <pci/pci.h> so that
 * drivers written against the QNX libpci API can be ported to QRV
 * with little or no source change.  We implement a subset sufficient
 * for our current drivers; unimplemented functions are still declared
 * and produce link errors when used, which is intentional.
 *
 * Omitted areas from the QNX 8.0 API in this initial port:
 *   - hierarchy partitioning and server-ID segmentation
 *   - chassis/slot numbering
 *   - capability module dynamic loading (pci_cap_t)
 *   - event notification (pci_event.h)
 *   - device reset
 *   - ROM enable/disable
 *   - ICI / NTB / MSI-X remap
 *   - bridge-specific read/write of secondary/subordinate buses
 *
 * SPDX-License-Identifier: Apache-2.0
 * Original QNX copyright:      (c) 2012, 2022, 2024 BlackBerry Limited.
 * Modifications copyright:     (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#ifndef _PCI_PCI_H_
#define _PCI_PCI_H_

#include <stdint.h>
#include <sys/types.h>
#include <errno.h>
#include <stdbool.h>

/* ------------------------------------------------------------------ *
 * Types and macros                                                   *
 * ------------------------------------------------------------------ */

#ifndef bool_t
typedef bool bool_t;
#endif
#ifndef int_t
typedef int  int_t;
#endif
#ifndef uint_t
typedef unsigned int uint_t;
#endif

#define PCI_LIB_VERSION     100     /* QRV libpci v1.0 */

/*
 * pci_bdf_t — uint32_t encoding Bus/Device/Function:
 *   xxxx xxxx xxxx xxxa bbbb bbbb dddd dfff
 * The ARI bit at position 16 is recognised but ARI itself isn't used
 * by any QRV hardware yet.
 */
typedef uint32_t pci_bdf_t;

#define PCI_BDF(_b_, _d_, _f_) \
    ((pci_bdf_t)((((_b_) & 0xFFu) << 8) | (((_d_) & 0x1Fu) << 3) | ((_f_) & 0x7u)))

#define _PCI_ARI_BIT           16
#define PCI_IS_ARI(_bdf_)      (((_bdf_) & ((pci_bdf_t)1 << _PCI_ARI_BIT)) != 0)
#define _PCI_BDF_FUNC(_bdf_)   ((((pci_bdf_t)(_bdf_)) >> 0) & 0x7u)
#define _PCI_BDF_DEV(_bdf_)    ((((pci_bdf_t)(_bdf_)) >> 3) & 0x1Fu)
#define _PCI_BDF_BUS(_bdf_)    ((((pci_bdf_t)(_bdf_)) >> 8) & 0xFFu)
#define _PCI_ARI_FUNC(_bdf_)   ((((pci_bdf_t)(_bdf_)) >> 0) & 0xFFu)
#define _PCI_ARI_DEV(_bdf_)    ((pci_bdf_t)0)
#define _PCI_ARI_BUS(_bdf_)    ((((pci_bdf_t)(_bdf_)) >> 8) & 0xFFu)

#define PCI_BUS(_bdf_)  (PCI_IS_ARI(_bdf_) ? _PCI_ARI_BUS(_bdf_)  : _PCI_BDF_BUS(_bdf_))
#define PCI_DEV(_bdf_)  (PCI_IS_ARI(_bdf_) ? _PCI_ARI_DEV(_bdf_)  : _PCI_BDF_DEV(_bdf_))
#define PCI_FUNC(_bdf_) (PCI_IS_ARI(_bdf_) ? _PCI_ARI_FUNC(_bdf_) : _PCI_BDF_FUNC(_bdf_))

#define PCI_BDF_NONE           ((pci_bdf_t)-1)
#define PCI_MAX_BUSES          256

/*
 * Configuration-space register types.
 */
typedef uint16_t pci_vid_t;
typedef uint16_t pci_did_t;
typedef uint16_t pci_cmd_t;
typedef uint16_t pci_stat_t;
typedef uint16_t pci_ssid_t;
typedef uint16_t pci_ssvid_t;
typedef uint8_t  pci_revid_t;
typedef uint8_t  pci_hdrType_t;
typedef uint8_t  pci_capid_t;
typedef uint8_t  pci_latency_t;
typedef uint8_t  pci_clsize_t;
typedef uint8_t  pci_busnum_t;
typedef uint32_t pci_ccode_t;       /* 24-bit: class | subclass | prog-if */

#define PCI_CCODE_CLASS(_cc_)    ((((pci_ccode_t)(_cc_)) >> 16) & 0xFFu)
#define PCI_CCODE_SUBCLASS(_cc_) ((((pci_ccode_t)(_cc_)) >> 8)  & 0xFFu)
#define PCI_CCODE_REG_IF(_cc_)   ((((pci_ccode_t)(_cc_)) >> 0)  & 0xFFu)
#define PCI_CCODE(_C_, _c_, _r_) \
    ((pci_ccode_t)((((_C_) & 0xFFu) << 16) | (((_c_) & 0xFFu) << 8) | ((_r_) & 0xFFu)))

#define PCI_VID_ANY             ((pci_vid_t)0xFFFFu)
#define PCI_DID_ANY             ((pci_did_t)0xFFFFu)
#define PCI_CCODE_SUBCLASS_ANY  0xFFu
#define PCI_CCODE_REG_IF_ANY    0xFFu
#define PCI_CCODE_ANY           PCI_CCODE(0xFFu, PCI_CCODE_SUBCLASS_ANY, PCI_CCODE_REG_IF_ANY)

/*
 * Handle returned from pci_device_attach().
 */
typedef void *pci_devhdl_t;

/*
 * Attach flags.  We currently accept any combination the caller asks
 * for and forward SHARED / OWNER / EXCLUSIVE / MULTI semantics to the
 * PCI server's existing PCI_SHARE / PCI_MGR_ATTACH bits.
 */
typedef enum {
    pci_attachFlags_e_SHARED              = 0,
    pci_attachFlags_e_EXCLUSIVE           = 1,
    pci_attachFlags_e_OWNER               = (1u << 1),
    pci_attachFlags_e_MULTI               = (1u << 2),
    pci_attachFlags_e_DETACH_DISCONNECT   = (1u << 3),
    pci_attachFlags_e_FULL_CONFIG_ACCESS  = (1u << 4),

    pci_attachFlags_OWNER           = (pci_attachFlags_e_SHARED | pci_attachFlags_e_OWNER),
    pci_attachFlags_MULTI_OWNER     = (pci_attachFlags_e_SHARED | pci_attachFlags_e_OWNER |
                                       pci_attachFlags_e_MULTI),
    pci_attachFlags_EXCLUSIVE_OWNER = (pci_attachFlags_e_EXCLUSIVE | pci_attachFlags_e_OWNER),

    pci_attachFlags_DEFAULT         = pci_attachFlags_OWNER,
} pci_attachFlags_t;

/*
 * Error codes — the low range mirrors errno values exactly, the high
 * range holds PCI-specific conditions.  This follows the QNX layout
 * so pci_strerror() handles both in the same switch.
 */
typedef enum {
    PCI_ERR_OK        = 0,
    PCI_ERR_EINVAL    = EINVAL,
    PCI_ERR_EALREADY  = EALREADY,
    PCI_ERR_ENODEV    = ENODEV,
    PCI_ERR_ENOENT    = ENOENT,
    PCI_ERR_EIO       = EIO,
    PCI_ERR_ENOTSUP   = ENOTSUP,
    PCI_ERR_ENOMEM    = ENOMEM,
    PCI_ERR_EEXIST    = EEXIST,
    PCI_ERR_EAGAIN    = EAGAIN,
    PCI_ERR_ENOSPC    = ENOSPC,

    pci_err_t_first   = 400,        /* above errno.h */

    PCI_ERR_REG_UNIMPLEMENTED = pci_err_t_first,
    PCI_ERR_LOCK_FAILURE,
    PCI_ERR_NOT_OWNER,
    PCI_ERR_ATTACH_LIMIT,
    PCI_ERR_ATTACH_EXCLUSIVE,
    PCI_ERR_ATTACH_SHARED,
    PCI_ERR_ATTACH_OWNED,
    PCI_ERR_IRQ_NOT_AVAIL,
    PCI_ERR_IRQ_CFG,
    PCI_ERR_ASPACE_NOT_AVAIL,
    PCI_ERR_ASPACE_CFG,
    PCI_ERR_ASPACE_INVALID,
    PCI_ERR_CAP_ENOTSUP,
    PCI_ERR_MMAP_DEV,
    PCI_ERR_MMAP_MEM,
    PCI_ERR_DEV_NOT_AVAIL,
    PCI_ERR_CFG_ACCESS,
    PCI_ERR_SERVER_NOT_AVAILABLE,

pci_err_t_last,
} pci_err_t;

/*
 * Request type — for calls that can be advisory vs mandatory.
 * For pci_device_read_ba() we typically pass MANDATORY.
 */
typedef enum {
    pci_reqType_e_MANDATORY   = 100,
    pci_reqType_e_ADVISORY,
    pci_reqType_e_UNSPECIFIED,
} pci_reqType_t;

/*
 * Base address space type + attributes, and the pci_ba_t returned
 * from pci_device_read_ba().
 */
typedef uint64_t pci_ba_val_t;

typedef enum {
    pci_asType_e_NONE = 0,
    pci_asType_e_MEM,
    pci_asType_e_IO,
} pci_asType_e;

typedef enum {
    pci_asAttr_e_NONE       = 0u,
    pci_asAttr_e_ALIGN      = (0x3Fu << 0),
    pci_asAttr_e_BIT_MASK   = (0x3u  << 14),
    pci_asAttr_e_16BIT      = ((0u << 14) & pci_asAttr_e_BIT_MASK),
    pci_asAttr_e_32BIT      = ((1u << 14) & pci_asAttr_e_BIT_MASK),
    pci_asAttr_e_64BIT      = ((2u << 14) & pci_asAttr_e_BIT_MASK),
    pci_asAttr_e_PREFETCH   = (1u << 16),
    pci_asAttr_e_CONTIG     = (1u << 18),
    pci_asAttr_e_EXPANSION_ROM = (1u << 19),
    pci_asAttr_e_ENABLED    = (1u << 20),
    pci_asAttr_e_INBOUND    = (1u << 22),
    pci_asAttr_e_OUTBOUND   = (1u << 23),
} pci_asAttr_e;

typedef struct {
    pci_ba_val_t addr;
    uint64_t     size;
    pci_asType_e type;
    pci_asAttr_e attr;
    int_t        bar_num;
} pci_ba_t;

/*
 * IRQ returned from pci_device_read_irq(): negative values mean invalid.
 */
typedef int_t pci_irq_t;

/* ------------------------------------------------------------------ *
 * API                                                                 *
 * ------------------------------------------------------------------ */

#ifdef __cplusplus
extern "C" {
#endif

/* Miscellaneous */
const char *pci_strerror(pci_err_t err);

/* Device attach / detach / find */
pci_devhdl_t pci_device_attach(pci_bdf_t bdf, pci_attachFlags_t flags, pci_err_t *err);
pci_err_t    pci_device_detach(pci_devhdl_t hdl);
pci_bdf_t    pci_device_find(uint32_t idx, pci_vid_t vid, pci_did_t did, pci_ccode_t classcode);
pci_bdf_t    pci_bdf(pci_devhdl_t hdl);

/* Simple Type-0 config-space register readers */
pci_err_t pci_device_read_vid(pci_bdf_t bdf, pci_vid_t *vid);
pci_err_t pci_device_read_did(pci_bdf_t bdf, pci_did_t *did);
pci_err_t pci_device_read_revid(pci_bdf_t bdf, pci_revid_t *revid);
pci_err_t pci_device_read_ssid(pci_bdf_t bdf, pci_ssid_t *ssid);
pci_err_t pci_device_read_ssvid(pci_bdf_t bdf, pci_ssvid_t *ssvid);
pci_err_t pci_device_read_ccode(pci_bdf_t bdf, pci_ccode_t *ccode);
pci_err_t pci_device_read_hdrType(pci_bdf_t bdf, pci_hdrType_t *hdrType);
pci_err_t pci_device_read_cmd(pci_bdf_t bdf, pci_cmd_t *cmd);
pci_err_t pci_device_read_status(pci_bdf_t bdf, pci_stat_t *status);
pci_err_t pci_device_read_latency(pci_bdf_t bdf, pci_latency_t *latency);
pci_err_t pci_device_read_clsize(pci_bdf_t bdf, pci_clsize_t *cache_linesz);
bool_t    pci_device_is_multi_func(pci_bdf_t bdf);

/* Capability walking (PCI spec offset 0x34, linked list in conf space) */
int_t     pci_device_find_capid(pci_bdf_t bdf, pci_capid_t capid);
int_t     pci_device_find_capid_next(pci_bdf_t bdf, pci_capid_t capid, int_t start_idx);
pci_err_t pci_device_read_capid(pci_bdf_t bdf, pci_capid_t *capid, uint32_t idx);

/* Per-attached-device info */
pci_err_t pci_device_read_irq(pci_devhdl_t hdl, int_t *nirq, pci_irq_t *irq);
pci_err_t pci_device_read_ba(pci_devhdl_t hdl, int_t *nba, pci_ba_t *ba,
                             pci_reqType_t reqType);

/* Raw config-space access (byte / word / dword / qword) */
pci_err_t pci_device_cfg_rd8(pci_bdf_t bdf,  uint32_t offset, uint8_t  *val);
pci_err_t pci_device_cfg_rd16(pci_bdf_t bdf, uint32_t offset, uint16_t *val);
pci_err_t pci_device_cfg_rd32(pci_bdf_t bdf, uint32_t offset, uint32_t *val);
pci_err_t pci_device_cfg_rd64(pci_bdf_t bdf, uint32_t offset, uint64_t *val);

pci_err_t pci_device_cfg_wr8 (pci_devhdl_t hdl, uint32_t offset, uint8_t  val, uint8_t  *val_p);
pci_err_t pci_device_cfg_wr16(pci_devhdl_t hdl, uint32_t offset, uint16_t val, uint16_t *val_p);
pci_err_t pci_device_cfg_wr32(pci_devhdl_t hdl, uint32_t offset, uint32_t val, uint32_t *val_p);
pci_err_t pci_device_cfg_wr64(pci_devhdl_t hdl, uint32_t offset, uint64_t val, uint64_t *val_p);

pci_err_t pci_device_write_cmd(pci_devhdl_t hdl, pci_cmd_t cmd, pci_cmd_t *cmd_p);
pci_err_t pci_device_write_status(pci_devhdl_t hdl, pci_stat_t status, pci_stat_t *status_p);

/* ------------------------------------------------------------------ *
 * MSI-X enable / disable                                              *
 *                                                                     *
 * Flat-style API (QRV): request N vectors on the attached device.     *
 * On success, the server programs the MSI-X table, sets MSI-X Enable  *
 * in the capability, clears INTx on the device, and stashes the N     *
 * vector numbers so that a subsequent pci_device_read_irq() returns   *
 * all N (instead of the single INTx IRQ it would return otherwise).   *
 *                                                                     *
 * NB: actual interrupt delivery needs a platform MSI controller --    *
 * AIA IMSIC on modern RISC-V (QEMU virt with                          *
 * `-machine virt,aia=aplic-imsic`), or the SiFive Unmatched's         *
 * DesignWare PCIe MSI block.  Without one, this call still succeeds   *
 * at the capability-programming level but the device's posted MSI     *
 * writes go nowhere.                                                   *
 * ------------------------------------------------------------------ */

/* Upper bound on the vector count a single pci_device_msix_enable()
 * call can request.  Drivers needing more should disable + batch. */
#ifndef PCI_MSIX_MAX_IRQS
#define PCI_MSIX_MAX_IRQS   32
#endif

pci_err_t pci_device_msix_enable(pci_devhdl_t hdl, uint_t nirq);
pci_err_t pci_device_msix_disable(pci_devhdl_t hdl);

#ifdef __cplusplus
}
#endif

#endif /* _PCI_PCI_H_ */
