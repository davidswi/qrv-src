/*
 * QRV Operating System — libpci: pci_strerror().
 *
 * Thread-safe string lookup for pci_err_t values.  Values that mirror
 * errno are delegated to strerror() so we don't duplicate libc's table.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <string.h>
#include <pci/pci.h>

const char *pci_strerror(pci_err_t err)
{
    switch (err) {
    case PCI_ERR_OK:                    return "no error";
    case PCI_ERR_REG_UNIMPLEMENTED:     return "register unimplemented";
    case PCI_ERR_LOCK_FAILURE:          return "lock acquisition failed";
    case PCI_ERR_NOT_OWNER:             return "caller is not the device owner";
    case PCI_ERR_ATTACH_LIMIT:          return "attach limit reached";
    case PCI_ERR_ATTACH_EXCLUSIVE:      return "device already exclusively attached";
    case PCI_ERR_ATTACH_SHARED:         return "device already attached shared";
    case PCI_ERR_ATTACH_OWNED:          return "device already owned";
    case PCI_ERR_IRQ_NOT_AVAIL:         return "IRQ not available";
    case PCI_ERR_IRQ_CFG:               return "IRQ configuration failed";
    case PCI_ERR_ASPACE_NOT_AVAIL:      return "address space not available";
    case PCI_ERR_ASPACE_CFG:             return "address space configuration failed";
    case PCI_ERR_ASPACE_INVALID:        return "address space invalid";
    case PCI_ERR_CAP_ENOTSUP:           return "capability not supported";
    case PCI_ERR_MMAP_DEV:              return "mmap of device memory failed";
    case PCI_ERR_MMAP_MEM:              return "mmap of system memory failed";
    case PCI_ERR_DEV_NOT_AVAIL:         return "device not available";
    case PCI_ERR_CFG_ACCESS:            return "configuration-space access failed";
    case PCI_ERR_SERVER_NOT_AVAILABLE:  return "PCI server not available";
    default:
        if ((int)err >= 0 && (int)err < pci_err_t_first)
            return strerror((int)err);
        return "unknown libpci error";
    }
}
