#
# Makefile for servers/slogger — system event logger (QRV-OS)
#
# Provides /dev/slog — circular buffer for system log messages.
# Used by all servers and drivers via slogf() in libc.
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

TARGET = slogger
OBJS   = main.o logger.o options.o externs.o \
         io_read.o io_write.o io_notify.o io_unblock.o io_unlink.o

all: $(TARGET)

%.o: %.c externs.h struct.h proto.h
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS) $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $(OBJS) $(LIBC)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
