#
# Makefile for QRV-OS dynamic linker (ld-qrv.so)
#
# Based on FreeBSD's rtld-elf, adapted for QRV-OS RISC-V.
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../libc

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I. -I$(ARCH) \
            -I$(LIBCDIR) -I$(LIBCDIR)/inc -I$(LIBCDIR)/alloc \
            -include $(LIBCDIR)/compat.h \
            -include rtld_compat.h \
            -DIN_RTLD
# RTLD_VERBOSE=1 enables trace output (ecall to kernel console)
ifdef RTLD_VERBOSE
CPPFLAGS += -DRTLD_VERBOSE
endif
CFLAGS   += -std=gnu17 -g -O2 -fpic -DPIC -ffreestanding \
            -ffunction-sections -fdata-sections
ASFLAGS  += -nostdinc -fpic -DPIC -I$(INCDIR) -I$(ARCHINCDIR) -I. -I$(ARCH) -DIN_RTLD
ifdef RTLD_VERBOSE
ASFLAGS  += -DRTLD_VERBOSE
endif

OBJDIR = obj

# Core rtld sources (from FreeBSD)
RTLD_SRCS = rtld.c map_object.c rtld_printf.c rtld_lock.c \
            rtld_malloc.c debug.c xmalloc.c

# QRV adaptation sources
QRV_SRCS = qrv_syscalls.c qrv_rtld_stubs.c

# RISC-V arch sources
ARCH_SRCS = $(ARCH)/reloc.c
ARCH_ASM  = $(ARCH)/rtld_start.S

# libc sources compiled into rtld (with -fpic)
LIBC_STRING_SRCS = memcpy.c memmove.c memset.c memcmp.c memchr.c \
    strcmp.c strcpy.c strncpy.c strcat.c strlen.c strncmp.c strdup.c \
    strchr.c strchrnul.c strrchr.c strstr.c strlcpy.c strlcat.c \
    strspn.c strcspn.c strpbrk.c strsep.c strtok.c bzero.c
LIBC_STDLIB_SRCS = strtol.c strtoul.c basename.c
LIBC_QNX_SRCS = sigemptyset.c sigfillset.c sigaddset.c sigdelset.c \
    sigismember.c posix_id.c
LIBC_1B_SRCS = mmap.c
# rtld redirects sigprocmask / sigaction calls via rtld_libc.h to
# qrv_rtld_* in qrv_syscalls.c, so the libc implementations of these
# functions (which now reach into the signal table in signal_state.c)
# are not needed here and would introduce unresolved PLT entries that
# break self-contained relocation.
LIBC_POSIX_SRCS =
LIBC_SUPPORT_SRCS = _vopen.c _connect.c _connect_entry.c _connect_ctrl.c \
    _connect_combine.c _connect_object.c _devctl.c __posixly_correct.c
LIBC_USER_SRCS = syscalls.c

RTLD_OBJS = $(addprefix $(OBJDIR)/, $(notdir $(RTLD_SRCS:.c=.o)))
QRV_OBJS  = $(addprefix $(OBJDIR)/, $(notdir $(QRV_SRCS:.c=.o)))
ARCH_OBJS = $(addprefix $(OBJDIR)/, $(notdir $(ARCH_SRCS:.c=.o)))
ASM_OBJS  = $(addprefix $(OBJDIR)/, $(notdir $(ARCH_ASM:.S=.o)))
LIBC_OBJS = $(addprefix $(OBJDIR)/lc_, \
    $(notdir $(LIBC_STRING_SRCS:.c=.o)) \
    $(notdir $(LIBC_STDLIB_SRCS:.c=.o)) \
    $(notdir $(LIBC_QNX_SRCS:.c=.o)) \
    $(notdir $(LIBC_1B_SRCS:.c=.o)) \
    $(notdir $(LIBC_POSIX_SRCS:.c=.o)) \
    $(notdir $(LIBC_SUPPORT_SRCS:.c=.o)) \
    $(notdir $(LIBC_USER_SRCS:.c=.o)))

ALL_OBJS = $(ASM_OBJS) $(RTLD_OBJS) $(QRV_OBJS) $(ARCH_OBJS) $(LIBC_OBJS)

all: ld-qrv.so

ld-qrv.so: $(ALL_OBJS) Symbol.map
	$(msg) LD $@
	$(Q)$(CC) -shared -nostdlib \
	    -Wl,-Bsymbolic,--version-script=Symbol.map \
	    -e .rtld_start -o $@ $(ALL_OBJS)

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(ARCH)/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(ARCH)/%.S | $(OBJDIR)
	$(msg) AS $@
	$(Q)$(CC) $(ASFLAGS) -c -o $@ $<

# libc sources — compiled with PIC into obj/lc_*.o
# Use libc's own CPPFLAGS (no rtld_compat.h)
LIBC_CPPFLAGS = -Wall -nostdinc \
    -isystem $(GCC_LIBDIR)/$(GCCVER)/include \
    -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) \
    -I$(LIBCDIR)/inc -I$(LIBCDIR)/alloc -include $(LIBCDIR)/compat.h
LIBC_CFLAGS = -std=gnu17 -g -fpic -DPIC -ffreestanding \
    -march=rv64g -mcmodel=medany -mno-relax \
    -ffunction-sections -fdata-sections

$(OBJDIR)/lc_%.o: $(LIBCDIR)/string/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/stdlib/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/qrv/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/1b/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/1/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/support/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR)/lc_%.o: $(LIBCDIR)/$(ARCH)/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(LIBC_CPPFLAGS) $(LIBC_CFLAGS) -c -o $@ $<

$(OBJDIR):
	$(Q)mkdir -p $@

clean:
	rm -rf $(OBJDIR) ld-qrv.so

.PHONY: all clean
