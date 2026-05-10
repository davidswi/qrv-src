#
# Makefile for lib/libgpt — GUID Partition Table parser
#
# Target build produces libgpt.a, linked into devb-* drivers.
# `make test` builds and runs a host-side self-test that exercises
# the parser against a synthetic in-memory GPT image.
#

include ../../def.mk

INCDIR  = ../../include
LIBCDIR = ../../lib/libc

# -I. for libgpt.h, -I$(INCDIR) for sys/types.h etc.
CPPFLAGS += -I. -I$(INCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

LIB     = libgpt.a
OBJS    = gpt.o crc32.o

all: $(LIB)

$(LIB): $(OBJS)
	$(msg) AR $@
	$(Q)$(AR) rcs $@ $^

%.o: %.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

# Host-side self-test — uses system gcc + system libc, portable C.
test: test_gpt
	./test_gpt

test_gpt: test_gpt.c gpt.c crc32.c libgpt.h
	$(msg) HOSTCC test_gpt
	$(Q)cc -std=gnu17 -Wall -Wextra -g -O0 -I. \
	    -o $@ test_gpt.c gpt.c crc32.c

clean:
	rm -f $(LIB) *.o test_gpt

.PHONY: all clean test
