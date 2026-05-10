#
# QRV login
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

CRT0 = $(LIBCDIR)/crt0.o
LIBC = $(LIBCDIR)/libc.qrl

PROG = login

all: $(PROG)

$(PROG): $(PROG).c $(CRT0) $(LIBC)
	$(msg) CC $@.o
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@.o $<
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $@.o $(LIBC)
	$(Q)rm -f $@.o

clean:
	rm -f $(PROG) $(PROG).o

.PHONY: all clean
