#
# Makefile for userland/devb-nvme — NVMe block driver (read-only, v0.24).
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc
LIBGPTDIR  = ../../lib/libgpt
LIBPCIDIR  = ../../lib/libpci

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -I$(LIBGPTDIR) \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

CRT0   = $(LIBCDIR)/crt0.o
LIBC   = $(LIBCDIR)/libc.qrl
LIBGPT = $(LIBGPTDIR)/libgpt.a
LIBPCI = $(LIBPCIDIR)/libpci.a

PROG   = devb-nvme
OBJS   = main.o nvme_ctrl.o nvme_admin.o nvme_io.o nvme_resmgr.o nvme_ist.o

all: $(PROG)

$(PROG): $(OBJS) $(CRT0) $(LIBC) $(LIBGPT) $(LIBPCI)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $(OBJS) $(LIBGPT) $(LIBPCI) $(LIBC)

%.o: %.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(PROG) *.o

.PHONY: all clean
