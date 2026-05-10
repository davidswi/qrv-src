#
# Makefile for userland/sloginfo — system log viewer (QRV-OS)
#
# SPDX-License-Identifier: Apache-2.0
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

CRT0   = $(LIBCDIR)/crt0.o
LIBC   = $(LIBCDIR)/libc.qrl

TARGET = sloginfo

all: $(TARGET)

sloginfo.o: sloginfo.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): sloginfo.o $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) sloginfo.o $(LIBC)

clean:
	rm -f sloginfo.o $(TARGET)

.PHONY: all clean
