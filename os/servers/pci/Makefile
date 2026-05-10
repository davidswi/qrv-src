#
# Makefile for servers/pci — PCI configuration server (QRV-OS)
#
# Based on QNX 6.6 pci-server (bios-v2 variant), adapted for RISC-V.
# Uses ECAM (Enhanced Configuration Access Mechanism) for PCIe config space.
# Primary target: SiFive Unmatched (FU740, PCIe Gen3 x8).
#
# SPDX-License-Identifier: Apache-2.0
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

CPPFLAGS += -I. -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

CRT0   = $(LIBCDIR)/crt0.o
LIBC   = $(LIBCDIR)/libc.qrl

TARGET = pci-server
OBJS   = pci_globals.o pci_config.o pci_scan.o pci_enum.o pci_resource.o \
         pci_bridge.o pci_client.o pci_attach.o pci_main.o ecam.o pci_msix.o \
         pci_dwmsi.o pci_dw_atu.o

all: $(TARGET)

%.o: %.c server.h pcidrvr.h pci_globals.h
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS) $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $(OBJS) $(LIBC)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
