#
# Makefile for taskman — the QRV-OS task manager (process/memory/path/system)
#
# Produces taskman.qkx: a relocatable ELF object (kernel extension)
# that the kernel loads from the CPIO modpkg at runtime.
#

include ../def.mk

INCDIR = ../include
ARCHINCDIR = ../kernel/arch/$(ARCH)/include

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -Isys/$(ARCH) -Imem -Imem/$(ARCH) \
            -I../kernel/include -Iinclude
CFLAGS += -std=gnu17 -g

OBJDIR = obj

# --- sys/ objects ---
SYS_OBJECTS = \
	sys/externs.o \
	sys/sysmgr_init.o \
	sys/sysmgr_conf.o \
	sys/sysmgr_cmd.o \
	sys/sysmgr_console.o \
	sys/support.o \
	sys/main.o \
	sys/message.o \
	sys/proc_loader.o \
	sys/proc_read.o \
	sys/loader_elf.o \
	sys/timestamp.o \
	sys/bootimage_init.o \
	sys/rsrcdbmgr_init.o \
	sys/rsrcdbmgr_list.o \
	sys/rsrcdbmgr_api.o \
	sys/rsrcdbmgr_cmd.o \
	sys/rsrcdbmgr_seed.o \
	sys/rsrcdbmgr_minor.o

# --- proc/ objects ---
PROC_OBJECTS = \
	proc/procmgr_init.o \
	proc/procmgr_misc.o \
	proc/procmgr_getsetid.o \
	proc/procmgr_session.o \
	proc/procmgr_setpgid.o \
	proc/procmgr_umask.o \
	proc/procmgr_daemon.o \
	proc/procmgr_event.o \
	proc/procmgr_resource.o \
	proc/procmgr_guardian.o \
	proc/procmgr_fork.o \
	proc/procmgr_spawn.o \
	proc/procmgr_posix_spawn.o \
	proc/procmgr_wait.o \
	proc/procmgr_syschan.o \
	proc/procmgr_detach.o \
	proc/procmgr_kill.o \
	proc/procmgr_exit.o \
	proc/procmgr_coredump.o \
	proc/procmgr_stack.o

# --- mem/ objects (platform-independent) ---
MEM_OBJECTS = \
	mem/memmgr_init.o \
	mem/memmgr_ctrl.o \
	mem/memmgr_fd.o \
	mem/memmgr_info.o \
	mem/memmgr_map.o \
	mem/memmgr_offset.o \
	mem/memmgr_shmem.o \
	mem/memmgr_support.o \
	mem/memmgr_tymem.o \
	mem/memmgr_debug_info.o \
	mem/mm_anmem.o \
	mem/mm_map.o \
	mem/mm_memobj.o \
	mem/mm_memref.o \
	mem/mm_pte.o \
	mem/mm_reference.o \
	mem/mm_rlimit.o \
	mem/mm_sysaddr.o \
	mem/$(ARCH)/pte_temp_map.o \
	mem/pa.o \
	mem/pageman/pageman_configure.o \
	mem/pageman/pageman_debuginfo.o \
	mem/pageman/pageman_dup.o \
	mem/pageman/pageman_fault.o \
	mem/pageman/pageman_madvise.o \
	mem/pageman/pageman_mapinfo.o \
	mem/pageman/pageman_mcreate.o \
	mem/pageman/pageman_mdestroy.o \
	mem/pageman/pageman_memobj_phys.o \
	mem/pageman/pageman_mmap.o \
	mem/pageman/pageman_mprotect.o \
	mem/pageman/pageman_msync.o \
	mem/pageman/pageman_munmap.o \
	mem/pageman/pageman_pmem_add.o \
	mem/pageman/pageman_resize.o \
	mem/pageman/pageman_swapper.o \
	mem/pageman/pageman_vaddrinfo.o \
	mem/pageman/pageman_vaddr_to_memobj.o \
	mem/pageman/pageman_validate.o \
	mem/$(ARCH)/cpu_pageman.o \
	mem/$(ARCH)/pageman_aspace.o \
	mem/$(ARCH)/pageman_init_mem.o \
	mem/$(ARCH)/pageman_map_xfer.o

# --- path/ objects ---
PATH_OBJECTS = \
	path/pathmgr_init.o \
	path/pathmgr_link.o \
	path/pathmgr_node.o \
	path/pathmgr_object.o \
	path/pathmgr_open.o \
	path/pathmgr_resolve.o \
	path/pathmgr_netmgr_pid.o \
	path/devmem.o \
	path/devnull.o \
	path/devstd.o \
	path/devtext.o \
	path/devtty.o \
	path/devzero.o \
	path/procfs.o \
	path/cpiofs.o \
	path/sysfs.o \
	path/namedsem.o

OBJECTS = $(addprefix $(OBJDIR)/, \
	$(SYS_OBJECTS) $(PROC_OBJECTS) $(MEM_OBJECTS) $(PATH_OBJECTS))

# --- Targets ---

all: taskman.qkx

# Link into a single relocatable object (kernel extension).
# libc symbols are resolved at load time from libc.qrl (dynamic linking).
# strip --strip-unneeded removes local symbols but keeps debug sections.
taskman.qkx: $(OBJECTS)
	$(msg) LD $@
	$(Q)$(LD) -r -o $@ $(OBJECTS)
	$(msg) SYM taskman.sym
	$(Q)$(OBJDUMP) -t $@ | sed '1,/SYMBOL TABLE/d; s/ .* / /; /^$$/d' | sort > taskman.sym
	$(msg) STRIP $@
	$(Q)$(STRIP) --strip-unneeded $@

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(Q)mkdir -p $(dir $@)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	$(Q)mkdir -p $@

clean:
	rm -rf $(OBJDIR) taskman.qkx taskman.sym

.PHONY: all clean
