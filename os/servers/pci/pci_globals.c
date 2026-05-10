/*
 * PCI server for QRV Operating System — global variable definitions
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2008, 2009, QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "pci_globals.h"

const pci_bus_t default_pci_bus = {
    0,                          /* minimum grant */
    255,                        /* maximum latency */
    0,                          /* devsel time = fast */
    1,                          /* we support fast back-to-back */
    1,                          /* we support prefetch */
    0,                          /* we don't support 66 Mhz */
    0,                          /* we don't support 64 bits */
    1,                          /* initially one device on bus (ie. us) */
    132000000,                  /* bandwidth: in 0.25us cycles/sec */
    0                           /* subordinate bus */
};

tPciDriver *pci_drivers;

uint8_t lastbus, endbus, cardbus;
uint8_t clast_bus, clast_devfn;
uint8_t *pciex_space = NULL;
int numdevices, listcount;
int scan_buses;
int map_irqs = 1;
int cur_scan_bus;
int dont_touch = 0, hw_override = 0;
int program_display_device = 0;
int mem_page_cnt;
int num_pci_bridges = 0;
int bridge_count = 0;
int num_host_bridges = 0;
int class_override = 0;
int use_msi = 1;                /* default is to use MSI interrupts */
int enable_crt_msi = 0;         /* Some video chips only use MSI for PME */
int device_without_bridge = 0;
int max_msi = 1;
uint32_t version, hardware;
uint32_t enum_xtrans_bridge = 0;
uint32_t host_bridge_class = 0xffffffff;
uint64_t mem_cpu_low, mem_cpu_high, mem_pci_low, mem_pci_high;
uint64_t io_cpu_low, io_cpu_high, io_pci_low, io_pci_high;
uint64_t pci_ex_bar = 0;
uint32_t pci_ex_size = 0;
tPciDevice *DeviceHead, *DeviceTail;
tPciDevice *last_device = NULL;
tBusMap *bus_map[2] = { NULL, NULL };

tAddrMap *pci_memory;
rsrc_alloc_t *mem_pages;
tPciBridge *pci_bridges = NULL;
void *ll_handle;
char *progname = "pci_server:";
char res_name[100];
resmgr_io_funcs_t io_funcs;
int verbose = 0;
