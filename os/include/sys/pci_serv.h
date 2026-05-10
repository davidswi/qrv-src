/*
 * $QNXLicenseC:
 * Copyright 2008, QNX Software Systems.
 *
 * Licensed under the Apache License, Version 2.0 (the "License"). You
 * may not reproduce, modify or distribute this software except in
 * compliance with the License. You may obtain a copy of the License
 * at: http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTIES OF ANY KIND, either express or implied.
 *
 * This file may contain contributions from others, either as
 * contributors under the License or as licensors under other terms.
 * Please review this entire file for other proprietary rights or license
 * notices, as well as the QNX Development Suite License Guide at
 * http://licensing.qnx.com/license-guide/ for other information.
 * $
 */


#ifndef _pci_serv_h_
#define _pci_serv_h_

#ifndef __PCI_H_INCLUDED
#include	<hw/pci.h>
#endif

#include	<sys/iomsg.h>

typedef	enum {
	IOM_PCI_READ_CONFIG_BYTE,
	IOM_PCI_READ_CONFIG_WORD,
	IOM_PCI_READ_CONFIG_DWORD,
	IOM_PCI_WRITE_CONFIG_BYTE,
	IOM_PCI_WRITE_CONFIG_WORD,
	IOM_PCI_WRITE_CONFIG_DWORD,
	IOM_PCI_READ_CONFIG_HANDLE,
	IOM_PCI_WRITE_CONFIG_HANDLE,
	IOM_PCI_FIND_DEVICE,
	IOM_PCI_FIND_CLASS,
	IOM_PCI_BIOS_PRESENT,
	IOM_PCI_MAP_ADDRESS,
	IOM_PCI_GET_VERSION,
	IOM_PCI_ATTACH_DEVICE,
	IOM_PCI_DETACH_DEVICE,
	IOM_PCI_MAP_IRQ,
	IOM_PCI_RESCAN_BUS,
	IOM_PCI_IRQ_ROUTING_OPTIONS,
	/*
	 * QRV additions (not present in original QNX pci_serv protocol):
	 * per-device MSI-X enable / disable.  Attach first, then call
	 * MSIX_ENABLE to program the capability and get the vector list.
	 */
	IOM_PCI_MSIX_ENABLE,
	IOM_PCI_MSIX_DISABLE
	} PCI_FUNCS;

struct _pci_present {
	uint32_t lastbus;
	uint32_t version;
	uint32_t hardware;
};

struct _pci_config {
	uint16_t bus;
	uint16_t devfunc;
	uint16_t offset;
	uint16_t count;
	uint8_t buffer [sizeof (struct _pci_config_regs)];
};

struct _pci_config_hdl {
	void	*handle;
	uint16_t offset;
	uint16_t count;
	size_t	size;
	uint8_t buffer [sizeof (struct _pci_config_regs)];
};
struct _pci_device {
	uint16_t deviceid;
	uint16_t vendorid;
	uint32_t index;
	uint32_t busnum;
	uint32_t devfuncnum;
};

struct _pci_class {
	uint32_t class;
	uint32_t index;
	uint32_t busnum;
	uint32_t devfuncnum;
};

struct _pci_map {
	uint32_t pciaddr;
	uint32_t cpuaddr;
	uint32_t flags;
};

struct _pci_map_irq {
	uint16_t bus;
	uint16_t devfunc;
	uint16_t intno;
	uint16_t intpin;
};

struct _pci_version {
	uint16_t version;
	uint16_t numdevices;
};

struct _pci_attach {
	uint32_t	flags;
	void	*handle;
	uint16_t	idx;
	uint16_t	filler;
	struct pci_dev_info configbuffer;
};

struct _pci_detach {
	void	*handle;
};

/*
 * MSI-X enable / disable (QRV extension).
 *
 * Enable: client sets handle + nirq_req, server fills nirq_got + the
 * irqlist[] (PLIC or AIA vectors depending on the platform's MSI
 * target; on platforms with no MSI controller, the call still
 * succeeds but the programmed Message Address resolves to nothing
 * and no interrupts are actually delivered).  Up to PCI_MSIX_MAX_IRQS
 * vectors per call; drivers that need more can batch.
 */
#define PCI_MSIX_MAX_IRQS   32

struct _pci_msix {
	void	*handle;
	uint32_t nirq_req;
	uint32_t nirq_got;
	uint32_t irqlist[PCI_MSIX_MAX_IRQS];
};

struct	_pci_route_opt {
	uint16_t	irq_info;
	uint16_t	buf_size;
	uint16_t	filler [2];
	uint8_t		buffer [512];
};

struct	_pci_reply_hdr {
	uint32_t	 reply_status;
	uint32_t	 reply_length;
};

struct	_pci_message {
	io_msg_t					 msg_hdr;
	struct	_pci_reply_hdr		 rep_hdr;
	union {
		struct _pci_present		 present;
		struct _pci_config		 config;
		struct _pci_config_hdl	 config_hdl;
		struct _pci_device		 device;
		struct _pci_class		 class;
		struct _pci_map			 map;
		struct _pci_version		 version;
		struct _pci_attach		 lock;
		struct _pci_detach		 unlock;
		struct _pci_map_irq		 map_irq;
		struct _pci_route_opt	 route_opt;
		struct _pci_msix		 msix;
		} msg;
};

#endif
