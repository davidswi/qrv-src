#
# Startup common (arch-independent) object list.
# Included by startup/Makefile (compilation) and arch/riscv/Makefile (linking).
#

STARTUP_COMMON_SRC = hardware_init common_options private ram addr_space hwi smp \
                     syspage_memory cpu_syspage_memory \
                     init_intrinfo init_raminfo

STARTUP_LIB_SRC = lib/mem lib/strtoul lib/getopt \
                  lib/typed_strings lib/util lib/cpio

STARTUP_ALL_SRC = $(STARTUP_COMMON_SRC) $(STARTUP_LIB_SRC)
