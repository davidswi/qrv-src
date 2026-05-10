#
# Makefile for userland/test — Syscall Conformance Test Suite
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

PROG   = syscall_testing
OBJS   = main.o timers.o sync.o printf_test.o setjmp_test.o signals_test.o

all: $(PROG)

%.o: %.c test.h
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(PROG): $(OBJS) $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $(OBJS) $(LIBC)

clean:
	rm -f $(OBJS) $(PROG)

.PHONY: all clean
