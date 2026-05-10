#
# Makefile for mount — mount/report filesystems (QRV-OS)
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -include $(LIBCDIR)/compat.h
CFLAGS   += -std=gnu17 -g

TARGET = mount
OBJS   = mount.o fstab.o vfslist.o

all: $(TARGET)

%.o: %.c
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(TARGET): $(OBJS) $(LIBCDIR)/crt0.o $(LIBCDIR)/libc.qrl
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(LIBCDIR)/crt0.o $(OBJS) $(LIBCDIR)/libc.qrl

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
