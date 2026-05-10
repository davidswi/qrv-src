/*
 * QRV Operating System — PCI server: MSI-X enable / disable.
 *
 * Called out of pci_main.c's IOM_PCI_MSIX_{ENABLE,DISABLE} handlers.
 * pci_msix_enable() programs the device's MSI-X table, sets the
 * MSI-X Enable bit in its capability, and disables INTx on the
 * device.  pci_msix_disable() undoes that.
 *
 * Vector allocation: today a per-server running counter that simply
 * hands out sequential vector numbers starting at PCI_MSI_VEC_BASE.
 * That is enough for the capability programming and for the client
 * to thread InterruptAttachThread()s against --- but nothing actually
 * delivers those interrupts until a platform MSI controller comes
 * online (AIA IMSIC on QEMU virt with `-machine virt,aia=aplic-imsic`,
 * or the FU740's DesignWare PCIe MSI block on the SiFive Unmatched).
 * When either one lands, replace the counter with the real EIID / MSI
 * index pool and the MSI-X path goes live without changing anything
 * above this file.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "pci_globals.h"
#include <sys/pci_serv.h>

/*
 * Base vector number for synthetic MSI vectors.  Deliberately well
 * above the PLIC vector space (PLIC_VECTOR_BASE + 128) so nothing
 * confuses a PLIC IRQ with an MSI vector.  Replace with a proper
 * per-controller allocator when AIA / DW MSI support lands.
 */
#define PCI_MSI_VEC_BASE    200
static uint32_t next_msi_vec = PCI_MSI_VEC_BASE;

/* Walk the server's device list looking for a handle match. */
static tPciDevice *find_dev(void *handle)
{
    tPciDevice *d = DeviceHead;
    while (d) {
        if (d == handle)
            return d;
        d = d->next;
    }
    return NULL;
}

int pci_msix_enable(void *handle, uint32_t nirq,
                    uint32_t *nirq_got, uint32_t *irqlist)
{
    tPciDevice *dev = find_dev(handle);
    uint32_t    msi_off, i;
    uint16_t    mess_ctrl, cmd;
    uint32_t    local[PCI_MSIX_MAX_IRQS * 2];   /* setup_msix layout */

    if (!dev)
        return PCI_DEVICE_NOT_FOUND;
    if (!(dev->PciType & PCI_TYPE_MSIX))
        return PCI_UNSUPPORTED_FUNCT;
    if (nirq == 0 || nirq > PCI_MSIX_MAX_IRQS)
        return PCI_BAD_REGISTER_NUMBER;
    if (nirq > dev->msix_req_cnt && dev->msix_req_cnt != 0)
        nirq = dev->msix_req_cnt;

    /*
     * setup_msix() expects irqlist[] as pairs: (slot_idx, msg_data).
     * slot_idx is which MSI-X table entry to write; msg_data is the
     * value the device's posted write will carry, which on DW PCIe
     * becomes the STATUS bit the RC sets on arrival.  So when a DW
     * MSI controller is live, msg_data MUST be a real DW MSI slot
     * (0..31) -- otherwise the hardware's STATUS bit is off-range and
     * the interrupt is silently lost.  On platforms without a DW
     * controller we fall back to the synthetic counter: nothing
     * delivers interrupts anyway, but the capability programming
     * still happens cleanly.
     */
    uint32_t dw_slots[PCI_MSIX_MAX_IRQS];
    int using_dw = (pci_dwmsi_target_addr() != 0 &&
                    pci_dwmsi_alloc_vectors(nirq, dw_slots) == 0);

    for (i = 0; i < nirq; i++) {
        local[i * 2]     = i;                           /* table slot idx */
        local[i * 2 + 1] = using_dw ? dw_slots[i]
                                    : next_msi_vec++;   /* msg_data       */
    }

    dev->msix_req_cnt = (uint8_t)nirq;
    msi_off = (uint32_t)dev->msix_off;

    /*
     * setup_msix() itself handles enabling memory-space on the device
     * long enough to write the table, then restores CMD if it toggled it.
     */
    if (setup_msix(dev->BusNumber, dev->DevFuncNumber, dev, local, (int)nirq))
        return PCI_SET_FAILED;

    /* Flip MSI-X Enable on. */
    PCI_read_config16(dev->BusNumber, dev->DevFuncNumber, msi_off + 2, 1, &mess_ctrl);
    mess_ctrl |= PCI_MSIX_ENABLE;
    PCI_write_config16(dev->BusNumber, dev->DevFuncNumber, msi_off + 2, 1, &mess_ctrl);

    /* Make sure the device isn't also routing INTx. */
    PCI_read_config16(dev->BusNumber, dev->DevFuncNumber,
                      offsetof(struct _pci_config_regs, Command), 1, &cmd);
    cmd |= PCI_COMMAND_INTX_DISABLE;
    PCI_write_config16(dev->BusNumber, dev->DevFuncNumber,
                       offsetof(struct _pci_config_regs, Command), 1, &cmd);

    dev->AttachFlags |= PCI_USE_MSIX;
    dev->msi_irq = PCI_MSIX;

    *nirq_got = nirq;
    for (i = 0; i < nirq; i++)
        irqlist[i] = local[i * 2 + 1];
    for (; i < PCI_MSIX_MAX_IRQS; i++)
        irqlist[i] = 0;

    return PCI_SUCCESS;
}

int pci_msix_disable(void *handle)
{
    tPciDevice *dev = find_dev(handle);
    uint32_t    msi_off;
    uint16_t    mess_ctrl, cmd;

    if (!dev)
        return PCI_DEVICE_NOT_FOUND;
    if (!(dev->PciType & PCI_TYPE_MSIX))
        return PCI_UNSUPPORTED_FUNCT;
    if (!(dev->AttachFlags & PCI_USE_MSIX))
        return PCI_SUCCESS;                     /* already off */

    msi_off = (uint32_t)dev->msix_off;

    /* Clear MSI-X Enable. */
    PCI_read_config16(dev->BusNumber, dev->DevFuncNumber, msi_off + 2, 1, &mess_ctrl);
    mess_ctrl &= (uint16_t)~(uint16_t)PCI_MSIX_ENABLE;
    PCI_write_config16(dev->BusNumber, dev->DevFuncNumber, msi_off + 2, 1, &mess_ctrl);

    /* Re-enable INTx for callers that want to fall back. */
    PCI_read_config16(dev->BusNumber, dev->DevFuncNumber,
                      offsetof(struct _pci_config_regs, Command), 1, &cmd);
    cmd &= (uint16_t)~(uint16_t)PCI_COMMAND_INTX_DISABLE;
    PCI_write_config16(dev->BusNumber, dev->DevFuncNumber,
                       offsetof(struct _pci_config_regs, Command), 1, &cmd);

    dev->AttachFlags &= ~(uint32_t)PCI_USE_MSIX;
    dev->msi_irq = 0;

    return PCI_SUCCESS;
}
