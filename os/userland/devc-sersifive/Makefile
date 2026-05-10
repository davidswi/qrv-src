#
# Makefile for userland/devc-sersifive — SiFive FU540/FU740 UART driver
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

PROG   = devc-sersifive

all: $(PROG)

$(PROG): main.o $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) main.o $(LIBC)

main.o: main.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(PROG) *.o

.PHONY: all clean
