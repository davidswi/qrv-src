#
# Makefile for arch-independent startup code.
# Compiles to obj/*.o; linked by kernel/arch/riscv/Makefile.
#

include ../../def.mk
include objects.mk

CPPFLAGS += -I../arch/$(ARCH)/include -I../../include -I../include
CFLAGS += -g -ffunction-sections -fdata-sections

OBJDIR = obj

OBJECTS = $(addprefix $(OBJDIR)/, $(addsuffix .o, $(STARTUP_ALL_SRC)))

all: $(OBJECTS)

$(OBJDIR)/%.o: %.c
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf $(OBJDIR)

.PHONY: all clean
