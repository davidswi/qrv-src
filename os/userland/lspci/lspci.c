/*
 * lspci — list PCI devices (QRV-OS).
 *
 * Uses libpci.  Before this was a client of /dev/pci, this file carried
 * its own copy of the message-protocol plumbing; now it's a thin loop
 * around pci_device_find + pci_device_read_*.
 *
 * Usage:
 *   lspci          one-line summary per device
 *   lspci -v       verbose (BARs, capabilities)
 *   lspci -vv      very verbose (full config header dump)
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pci/pci.h>

static const char *class_name(pci_ccode_t cc)
{
    uint8_t base = (uint8_t)PCI_CCODE_CLASS(cc);
    uint8_t sub  = (uint8_t)PCI_CCODE_SUBCLASS(cc);

    switch (base) {
    case 0x00: return sub == 0x01 ? "VGA compatible controller" : "Unclassified device";
    case 0x01:
        switch (sub) {
        case 0x00: return "SCSI storage controller";
        case 0x01: return "IDE interface";
        case 0x04: return "RAID bus controller";
        case 0x05: return "ATA controller";
        case 0x06: return "SATA controller";
        case 0x08: return "NVM controller";
        default:   return "Mass storage controller";
        }
    case 0x02: return "Network controller";
    case 0x03: return sub == 0x00 ? "VGA compatible controller" : "Display controller";
    case 0x04: return "Multimedia controller";
    case 0x05: return "Memory controller";
    case 0x06:
        switch (sub) {
        case 0x00: return "Host bridge";
        case 0x01: return "ISA bridge";
        case 0x04: return "PCI bridge";
        case 0x07: return "CardBus bridge";
        case 0x80: return "Bridge device";
        default:   return "Bridge";
        }
    case 0x07: return sub == 0x00 ? "Serial controller" : "Communication controller";
    case 0x08: return "System peripheral";
    case 0x09: return "Input device controller";
    case 0x0c:
        switch (sub) {
        case 0x03: return "USB controller";
        case 0x05: return "SMBus";
        default:   return "Serial bus controller";
        }
    case 0x0d: return "Wireless controller";
    case 0x0e: return "Intelligent controller";
    case 0xff: return "Unassigned class";
    default:   return "Unknown device";
    }
}

static const char *cap_name(pci_capid_t id)
{
    switch (id) {
    case 0x01: return "Power Management";
    case 0x03: return "VPD";
    case 0x05: return "MSI";
    case 0x07: return "PCI-X";
    case 0x10: return "PCI Express";
    case 0x11: return "MSI-X";
    default:   return NULL;
    }
}

static void print_bars_from_config(pci_bdf_t bdf, pci_hdrType_t hdr_type)
{
    int num_bars = ((hdr_type & 0x7f) == 0) ? 6 : 2;

    for (int i = 0; i < num_bars; i++) {
        uint32_t bar = 0;
        if (pci_device_cfg_rd32(bdf, (uint32_t)(0x10 + i * 4), &bar) != PCI_ERR_OK)
            continue;
        if (bar == 0)
            continue;

        if (bar & 1) {
            printf("\tI/O ports at %04x\n", bar & ~3u);
        } else {
            const char *type = (bar & 0x08) ? "prefetchable" : "non-prefetchable";
            int is_64 = ((bar >> 1) & 3) == 2;

            if (is_64 && i + 1 < num_bars) {
                uint32_t bar_hi = 0;
                pci_device_cfg_rd32(bdf, (uint32_t)(0x14 + i * 4), &bar_hi);
                uint64_t addr = ((uint64_t)bar_hi << 32) | (bar & ~0xfu);
                printf("\tMemory at %016llx (64-bit, %s)\n",
                       (unsigned long long)addr, type);
                i++;
            } else {
                printf("\tMemory at %08x (32-bit, %s)\n", bar & ~0xfu, type);
            }
        }
    }
}

static void print_capabilities(pci_bdf_t bdf)
{
    uint32_t idx = 0;
    pci_capid_t id;

    /* Walk all capabilities linearly using libpci's linear index */
    while (pci_device_read_capid(bdf, &id, idx) == PCI_ERR_OK) {
        const char *name = cap_name(id);
        /*
         * For the offset we re-derive by walking the linked list to
         * match the index — this keeps the client code readable at
         * the cost of a few config-space reads.
         */
        printf("\t[cap %u] %s%s(id=%02x)\n",
               idx, name ? name : "Unknown ", name ? " " : "", id);
        idx++;
    }
}

static void print_config_dump(pci_bdf_t bdf)
{
    printf("\tConfig space dump:\n");
    for (int off = 0; off < 64; off += 16) {
        printf("\t  %02x:", off);
        for (int i = 0; i < 16; i += 4) {
            uint32_t val;
            if (pci_device_cfg_rd32(bdf, (uint32_t)(off + i), &val) == PCI_ERR_OK)
                printf(" %08x", val);
            else
                printf(" ????????");
        }
        printf("\n");
    }
}

static void print_device(pci_bdf_t bdf, int verbosity)
{
    pci_vid_t vid = 0;
    pci_did_t did = 0;
    pci_revid_t rev = 0;
    pci_ccode_t cc = 0;
    pci_hdrType_t hdr = 0;

    pci_device_read_vid(bdf, &vid);
    pci_device_read_did(bdf, &did);
    pci_device_read_revid(bdf, &rev);
    pci_device_read_ccode(bdf, &cc);
    pci_device_read_hdrType(bdf, &hdr);

    printf("%02x:%02x.%x %s [%04x]: %04x:%04x (rev %02x)\n",
           (unsigned)PCI_BUS(bdf), (unsigned)PCI_DEV(bdf),
           (unsigned)PCI_FUNC(bdf),
           class_name(cc),
           (unsigned)((cc >> 8) & 0xFFFFu),
           vid, did, rev);

    if (verbosity >= 1) {
        if ((hdr & 0x7f) == 0) {
            pci_ssvid_t ssvid = 0;
            pci_ssid_t  ssid  = 0;
            pci_device_read_ssvid(bdf, &ssvid);
            pci_device_read_ssid(bdf, &ssid);
            printf("\tSubsystem: %04x:%04x\n", ssvid, ssid);
        }
        uint8_t int_line = 0, int_pin = 0;
        pci_device_cfg_rd8(bdf, 0x3c, &int_line);
        pci_device_cfg_rd8(bdf, 0x3d, &int_pin);
        if (int_pin != 0)
            printf("\tInterrupt: pin %c routed to IRQ %d\n",
                   'A' + int_pin - 1, int_line);

        print_bars_from_config(bdf, hdr);
        print_capabilities(bdf);
    }
    if (verbosity >= 2)
        print_config_dump(bdf);
}

int main(int argc, char *argv[])
{
    int verbosity = 0;
    int opt;

    while ((opt = getopt(argc, argv, "v")) != -1) {
        switch (opt) {
        case 'v':  verbosity++; break;
        default:
            fprintf(stderr, "Usage: %s [-v|-vv]\n", argv[0]);
            return 1;
        }
    }

    uint32_t idx = 0;
    pci_bdf_t bdf;
    int count = 0;

    while ((bdf = pci_device_find(idx, PCI_VID_ANY, PCI_DID_ANY,
                                  PCI_CCODE_ANY)) != PCI_BDF_NONE) {
        print_device(bdf, verbosity);
        count++;
        idx++;
    }
    if (count == 0)
        printf("No PCI devices found.\n");
    return 0;
}
