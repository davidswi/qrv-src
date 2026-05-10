/*
 * PCI server for QRV Operating System — shared globals and prototypes
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2008, 2009, QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#ifndef _PCI_GLOBALS_H
#define _PCI_GLOBALS_H

struct _dev_list;
#define IOFUNC_OCB_T    struct _dev_list

#include <server.h>

#define MAX_BUSES   10

union _pci_data {
    struct _pci_present     present;
    struct _pci_config      config;
    struct _pci_config_hdl  config_hdl;
    struct _pci_device      device;
    struct _pci_class       class;
    struct _pci_map         map;
    struct _pci_version     version;
    struct _pci_attach      lock;
    struct _pci_detach      unlock;
    struct _pci_map_irq     map_irq;
    struct _pci_route_opt   route_opt;
    struct _pci_msix        msix;
};

/* Default bus parameters for PCIe */
extern const pci_bus_t default_pci_bus;

/* --- Shared globals --- */

extern tPciDriver      *pci_drivers;
extern void         *ll_handle;
extern int          verbose;
extern char         *progname;

extern uint8_t      lastbus, endbus, cardbus;
extern uint8_t      clast_bus, clast_devfn;
extern uint8_t      *pciex_space;
extern int          numdevices, listcount;
extern int          scan_buses;
extern int          map_irqs;
extern int          cur_scan_bus;
extern int          dont_touch, hw_override;
extern int          program_display_device;
extern int          mem_page_cnt;
extern int          num_pci_bridges;
extern int          bridge_count;
extern int          num_host_bridges;
extern int          class_override;
extern int          use_msi;
extern int          enable_crt_msi;
extern int          device_without_bridge;
extern int          max_msi;
extern uint32_t     version, hardware;
extern uint32_t     enum_xtrans_bridge;
extern uint32_t     host_bridge_class;
extern uint64_t     mem_cpu_low, mem_cpu_high, mem_pci_low, mem_pci_high;
extern uint64_t     io_cpu_low, io_cpu_high, io_pci_low, io_pci_high;
extern uint64_t     pci_ex_bar;
extern uint32_t     pci_ex_size;
extern tPciDevice       *DeviceHead, *DeviceTail;
extern tPciDevice       *last_device;
extern tBusMap       *bus_map[2];
extern tAddrMap   *pci_memory;
extern rsrc_alloc_t *mem_pages;
extern tPciBridge *pci_bridges;
extern char         res_name[100];
extern resmgr_io_funcs_t io_funcs;

/* --- pci_config.c --- */

ssize_t pci_slogf(int opcode, int severity, char *fmt, ...);
int     pci_bios_present(uint32_t *last_bus, uint32_t *vers, uint32_t *hardw);
int     find_pciex_device(uint8_t bus, uint8_t devfn);
int     pciex_check(uint8_t bus, uint8_t devfn, uint32_t offset, uint32_t cnt);
int     PCI_read_config8(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);
int     PCI_read_config16(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);
int     PCI_read_config32(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);
int     PCI_write_config8(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);
int     PCI_write_config16(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);
int     PCI_write_config32(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t cnt, void *buf);

/* --- pci_resource.c --- */

tBusMap *alloc_bus(uint8_t pribus, uint8_t secbus);
tBusMap *find_bus(uint8_t bus);
int     make_name(uint32_t flags, uint8_t bus, uint8_t pref);
int     reserve_resource(uint64_t start, uint64_t end, uint32_t flags, uint8_t bus, uint8_t pref);
int     find_ranges(void);
int     check_range(uint64_t start, uint64_t length, int type, uint8_t bus);
int     pci_alloc_resource(struct BaseRegister *BaseReg, uint32_t align, uint8_t bus);
int     pci_free_resource(struct BaseRegister *BaseReg, uint8_t bus);
uint32_t pci_alloc_irq(uint32_t *list, int cnt, uint8_t bus, int msi);
uint32_t pci_free_irq(tPciDevice *device);
int     pci_reserve_irq(uint32_t irq);
int     configure_bridge_io(uint8_t bus, uint8_t devfn, uint64_t start, uint64_t end);
int     configure_bridge_mem(uint8_t bus, uint8_t devfn, uint64_t start, uint64_t end);
int     configure_bridge_pref(uint8_t bus, uint8_t devfn, uint64_t start, uint64_t end);
int     allocate_resource(uint32_t addr, uint32_t length, uint32_t flags, uint8_t bus);
int     alloc_resource(uint64_t address, uint32_t size, uint32_t flags, uint8_t bus, uint8_t pref);

/* --- pci_bridge.c --- */

int     configure_bridge(uint8_t bus, uint8_t devfunc, uint8_t sec_bus);
int     setup_cardbus_bridge(uint8_t Bus, uint8_t DevFn, tPciDevice *Dev, uint8_t secbus);
int     traverse_back(uint8_t sub_bus);
int     power_down_device(uint8_t bus, uint8_t devfunc, tPciDevice *dev);
int     power_up_device(uint8_t bus, uint8_t devfunc, tPciDevice *dev);

/* --- pci_scan.c --- */

void    on_pci(uint8_t bus, uint8_t devfn, uint16_t flags);
uint16_t off_pci(uint8_t bus, uint8_t devfn, uint32_t class);
int     check_capabilities(uint8_t bus, uint8_t devfn, tPciDevice *device);
uint64_t window_size(uint8_t bus, uint8_t devfn, uint32_t off, uint32_t type, uint32_t reg_64);
int     scan_windows(uint8_t bus, uint8_t devfn, tPciDevice *device);
int     scan_device(uint8_t bus, uint8_t SecBus, uint8_t devfn);
int     setup_pci2pci_bridges(uint8_t bus);
int     find_host_bridge(uint32_t class);
void    find_all(void);
void    dump_bridge(int bus, int devfn);
int     find_bridges(void);
int     scan_all(void);
int     rescan(void);

/* --- pci_client.c --- */

tPciDevice *search_class(uint32_t class, uint32_t idx);
tPciDevice *search_vendor(uint32_t vendor, uint32_t vendor_mask, uint32_t idx);
tPciDevice *search_venddev(uint32_t vendor, uint32_t device, uint32_t vendor_mask,
                       uint32_t device_mask, uint32_t idx);
tPciDevice *search_busdev(uint8_t bus, uint8_t devfunc);
int     PCI_GetVersion(uint16_t *Version, uint16_t *NumSysDevices);
int     PCI_find_device(uint32_t DeviceId, uint32_t VendorId, uint32_t Index,
                        uint8_t *bus, uint8_t *devfn);
int     PCI_find_class(uint32_t ClassCode, uint32_t Index,
                       uint8_t *bus, uint8_t *devfn);
int     irq_ok(uint8_t bus, uint8_t devfn);
int     same_int(uint8_t bus, uint8_t devfn);
int     is_not_bridge(uint8_t bus, uint8_t devfn);
int     PCI_translation(void *ll_handle, struct pci_dev_info *ConfigBuffer);
tPciDevice *validate_handle(tPciDevice *handle);
void    fill_base(struct pci_dev_info *ConfigBuffer, tPciDevice *dev_ptr);
void    fill_config(struct pci_dev_info *ConfigBuffer, tPciDevice *dev_ptr);
int     check_flags(tPciDevice *dev_ptr, uint32_t flags);
int     addup_resources(tPciDevice *dev_ptr, uint32_t flags, int show_pci,
                        int cardbus_device, int next_attach);
int     setup_msix(uint8_t bus, uint8_t devfn, tPciDevice *dev_ptr,
                   uint32_t *irqlist, int num_irq);
int     get_an_irq(tPciDevice *dev_ptr, int cardbus_device, uint32_t flags,
                   int next_attach, int *local_errno);

/* --- pci_msix.c --- */

int     pci_msix_enable(void *handle, uint32_t nirq,
                        uint32_t *nirq_got, uint32_t *irqlist);
int     pci_msix_disable(void *handle);

/* --- pci_dwmsi.c --- */

int      pci_dwmsi_init(paddr_t dbi_base, size_t dbi_size, uint32_t plic_irq);
uint32_t pci_dwmsi_target_addr(void);
int      pci_dwmsi_alloc_vectors(uint32_t nirq, uint32_t *out_slots);
void     pci_dwmsi_free_vectors(uint32_t nirq, const uint32_t *slots);

/* --- pci_dw_atu.c --- */

/* DesignWare iATU CFG TLP types -- pass to pci_dw_atu_aim_cfg(). */
#define DW_ATU_CFG0    0x4   /* immediate child bus (e.g. bus 1)   */
#define DW_ATU_CFG1    0x5   /* downstream of any bridge (bus >=2) */

int      pci_dw_atu_init(uint64_t dbi_pa);
int      pci_dw_atu_aim_cfg(uint8_t bus, uint8_t slot, uint8_t func,
                            int type, uint64_t cfg_pa, size_t cfg_size);
uint32_t pci_dw_dbi_read32(uint32_t off);
void     pci_dw_dbi_write32(uint32_t off, uint32_t val);

/* --- pci_attach.c --- */

tPciDevice *PCI_attach_device(void *handle, uint32_t flags, uint16_t idx,
                          struct pci_dev_info *ConfigBuffer,
                          tPciDevList *list, int *local_errno);
int     release_resources(tPciDevice *device);
int     PCI_detach_device(void *handle, tPciDevList *list, int close_flag);
int     setup_pci_io(uint64_t io_size);
int     setup_pci_pref(uint64_t pref_size);
int     setup_pci_mem(uint64_t mem_size);

/* --- pci_main.c --- */

int     PCI_Startup(void);
IOFUNC_OCB_T *PCI_OcbCalloc(resmgr_context_t *ctp, iofunc_attr_t *attr);
void    PCI_OcbFree(IOFUNC_OCB_T *list);
int     PCI_IoMsg(resmgr_context_t *ctp, io_msg_t *msg, IOFUNC_OCB_T *ocb,
                  iofunc_attr_t *attr);
void    pci_signal_handler(int signo);
void    pci_resmgr_loop(resmgr_context_t *ctp);

/* ECAM driver entry (from ecam.c) */
extern pdrvr_entry_t ecam_entry;

#endif
