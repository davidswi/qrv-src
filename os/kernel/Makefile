#
# Kernel Makefile -- compiles kernel objects only (linking done by arch/).
#

include ../def.mk
include objects.mk

CPPFLAGS += -I. -Iarch/$(ARCH)/include -I../include -Iinclude
CFLAGS += -g -ffunction-sections -fdata-sections

OBJDIR = obj

OBJECTS = $(addprefix $(OBJDIR)/, $(addsuffix .o, $(KER_ALL_SRC)))

all: $(OBJECTS)

$(OBJDIR)/%.o: %.c
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf $(OBJDIR)

.PHONY: all clean
