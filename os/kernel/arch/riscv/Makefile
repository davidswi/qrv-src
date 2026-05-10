#
# Makefile for QRV-OS kernel (startup + arch + kernel, linked together)
#
# Single-pass link.  When CONFIG_KERNEL_MODULE_LOADER=y (default),
# EXPORT_SYMBOL() in source files populates the .ksymtab section
# directly — no gen_ksymtab.sh or two-pass link needed.
#

include ../../../def.mk
include ../../objects.mk
include ../../startup/objects.mk

CPPFLAGS += -Iinclude -I../../../include -I../../include
CFLAGS += -g
LDFLAGS = -z max-page-size=4096

OBJDIR = startup/obj
KERDIR = ../..
STARTUP_COMMON_DIR = ../../startup
STARTUP_COMMON_OBJDIR = $(STARTUP_COMMON_DIR)/obj
KER_OBJDIR = $(KERDIR)/obj

# --- Arch-specific startup objects (remain here) ---

STARTUP_SRC = head startup_entry board init_asinfo \
              print_syspage mmu debug arch_init init_cpu

# Platform-dependent
PLAT = platform/qemu_virt
PLAT_SRC = mem

OBJECTS = $(addprefix $(OBJDIR)/, $(addsuffix .o, $(STARTUP_SRC))) \
          $(addprefix $(OBJDIR)/plat/, $(addsuffix .o, $(PLAT_SRC)))

# --- Startup common objects (compiled by startup/Makefile) ---

STARTUP_COMMON_OBJECTS = $(addprefix $(STARTUP_COMMON_OBJDIR)/, \
                           $(addsuffix .o, $(STARTUP_ALL_SRC)))

# --- RISC-V arch objects (kernel CPU-specific code) ---

ARCH_SRC = cpu_misc cpu_elf_reloc trap_handler ker_exit kernel context_switch \
           cpu_pgtable plic trap \
           xfer_jmp kercalls
ARCH_OBJECTS = $(addprefix $(OBJDIR)/arch/, $(addsuffix .o, $(ARCH_SRC)))

# --- Kernel objects (compiled by kernel/Makefile) ---

KERFLAGS = $(CPPFLAGS) $(CFLAGS) -I$(KERDIR) -I$(KERDIR)/include
KER_OBJECTS = $(addprefix $(KER_OBJDIR)/, $(addsuffix .o, $(KER_ALL_SRC)))

# All objects for linking (without ksymtab_gen)
ALL_LINK_OBJS = $(OBJECTS) $(STARTUP_COMMON_OBJECTS) $(ARCH_OBJECTS) $(KER_OBJECTS)

# --- Build rules ---

all: qrv-kernel

qrv-kernel: $(ALL_LINK_OBJS) qrv_kernel.ld
	$(msg) LD $@
	$(Q)$(LD) $(LDFLAGS) -T qrv_kernel.ld -o $@ $(ALL_LINK_OBJS)
	$(msg) SYM $@.sym
	$(Q)$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' > qrv-kernel.sym
	$(msg) BIN $@.bin
	$(Q)$(OBJCOPY) -O binary $@ $@.bin

# Ensure startup common objects are built
$(STARTUP_COMMON_OBJECTS): | startup_common

startup_common:
	$(Q)$(MAKE) -C $(STARTUP_COMMON_DIR)

# Ensure kernel objects are built by delegating to kernel/Makefile.
# Order-only prerequisite: always run make -C kernel, but only relink
# if an actual .o timestamp changed.
$(KER_OBJECTS): | kernel_objects

kernel_objects:
	$(Q)$(MAKE) -C $(KERDIR)

# Startup objects
$(OBJDIR)/%.o: startup/%.c | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: startup/%.S | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) AS $@
	$(Q)$(CC) $(CPPFLAGS) $(ASFLAGS) $(CFLAGS) -c -o $@ $<

# Platform objects
$(OBJDIR)/plat/%.o: $(PLAT)/%.c | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

# Arch objects
$(OBJDIR)/arch/%.o: %.c | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(KERFLAGS) -c -o $@ $<

$(OBJDIR)/arch/%.o: %.S | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) AS $@
	$(Q)$(CC) $(CPPFLAGS) $(ASFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	$(Q)mkdir -p $@

clean:
	rm -rf $(OBJDIR) qrv-kernel qrv-kernel.bin qrv-kernel.asm qrv-kernel.sym

.PHONY: all clean kernel_objects startup_common
