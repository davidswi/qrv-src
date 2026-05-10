#
# Common definition for all projects.
#

-include $(dir $(lastword $(MAKEFILE_LIST))).config

# Architecture (from Kconfig)
ifeq ($(CONFIG_ARCH_RISCV),y)
  export ARCH = riscv
  export VARIANT = 64
  TOOLPREFIX = riscv64-linux-gnu-
  GCC_LIBDIR = /usr/lib/gcc-cross/riscv64-linux-gnu
else ifeq ($(CONFIG_ARCH_X86_64),y)
  export ARCH = x86_64
  export VARIANT = 64
  TOOLPREFIX =
  GCC_LIBDIR = /usr/lib/gcc/x86_64-linux-gnu
else ifneq ($(filter defconfig menuconfig guiconfig,$(MAKECMDGOALS)),)
  # Kconfig targets work without .config — skip arch setup
  ARCH = none
  TOOLPREFIX = none-
else
  $(error No architecture selected — run "make defconfig" or "make menuconfig")
endif
export ARCHVAR = $(ARCH)$(VARIANT)

# Quiet build (V=1 for verbose)
ifeq ($(V),1)
  Q =
  msg = @:
else
  Q = @
  msg = @printf '  %-8s %s\n'
  MAKEFLAGS += --no-print-directory
endif

# Tools

CC = $(TOOLPREFIX)gcc
AS = $(TOOLPREFIX)gas
LD = $(TOOLPREFIX)ld
AR = $(TOOLPREFIX)ar
OBJCOPY = $(TOOLPREFIX)objcopy
OBJDUMP = $(TOOLPREFIX)objdump
STRIP = $(TOOLPREFIX)strip
NM = $(TOOLPREFIX)nm

# GCC version
GCCVER := $(shell $(TOOLPREFIX)gcc -dumpversion)

# Flags
CPPFLAGS = -Wall -nostdinc
CPPFLAGS += -isystem $(GCC_LIBDIR)/$(GCCVER)/include
ASFLAGS = -D__ASSEMBLY__ -fno-pie
CFLAGS = -O2 -Wconversion -fno-strict-aliasing
CFLAGS += -ffreestanding -fno-common -nostdlib
CFLAGS += -fno-pie -fno-builtin

# Arch-specific flags (common to all targets)
ifeq ($(ARCH),riscv)
  CFLAGS += -march=rv64g -mcmodel=medany -mno-relax
else ifeq ($(ARCH),x86_64)
  CFLAGS += -mno-red-zone
endif

# Extra flags for kernel/startup code only (not libc or userland)
ifeq ($(ARCH),x86_64)
  KERNEL_CFLAGS = -mcmodel=kernel -mno-sse -mno-sse2
endif
