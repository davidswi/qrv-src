#
# Makefile for esh — embedded shell (QRV-OS)
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

TARGET = esh

all: $(TARGET)

esh.o: esh.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): esh.o $(LIBCDIR)/crt0.o $(LIBCDIR)/libc.qrl
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(LIBCDIR)/crt0.o esh.o $(LIBCDIR)/libc.qrl

clean:
	rm -f esh.o $(TARGET)

.PHONY: all clean
