#
# Makefile for lib/libpci — client library for /dev/pci.
#
# Produces libpci.a, consumed by drivers and tools that talk to the PCI
# server.  The public header is include/pci/pci.h.
#

include ../../def.mk

INCDIR  = ../../include
LIBCDIR = ../../lib/libc

CPPFLAGS += -I$(INCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

LIB     = libpci.a
OBJS    = pci_client.o pci_strerror.o

all: $(LIB)

$(LIB): $(OBJS)
	$(msg) AR $@
	$(Q)$(AR) rcs $@ $^

%.o: %.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(LIB) *.o

.PHONY: all clean
