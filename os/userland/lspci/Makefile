#
# Makefile for userland/lspci — PCI bus lister (QRV-OS)
#
# SPDX-License-Identifier: Apache-2.0
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc
LIBPCIDIR  = ../../lib/libpci

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

CRT0   = $(LIBCDIR)/crt0.o
LIBC   = $(LIBCDIR)/libc.qrl
LIBPCI = $(LIBPCIDIR)/libpci.a

TARGET = lspci

all: $(TARGET)

lspci.o: lspci.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): lspci.o $(CRT0) $(LIBC) $(LIBPCI)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) lspci.o $(LIBPCI) $(LIBC)

clean:
	rm -f lspci.o $(TARGET)

.PHONY: all clean
