#
# Kernel object list -- single source of truth.
# Included by kernel/Makefile (compilation) and arch/riscv/Makefile (linking).
#

KER_SRC = init kernel_entry kernel_init kprintf ker_ring0 ker_channel \
          ker_connect kexterns emm walk_asinfo idle ker_init \
          modpkg_elf stubs ker_call_tbl ker_sys ker_thread ker_message ker_sched \
          ker_sync ker_timer ker_clock ker_fastmsg ker_interrupt \
          kmutex shutdown \
          trace+instr/ker_trace trace+instr/ker_instr \
          trace+instr/tr_dumper

ifdef CONFIG_KERNEL_MODULE_LOADER
KER_SRC += ksymtab kerlink
endif

ifdef CONFIG_STALL_DETECTOR
KER_SRC += stall_detector
endif
# Note: kercalls is arch-specific (RISC-V __kercall_dispatch).
# It's built as part of ARCH_SRC in kernel/arch/riscv/Makefile.

KER_NANO_SRC = nano/nano_alloc nano/nano_object nano/nano_vector \
               nano/nano_thread nano/nano_sched nano/nano_event \
               nano/nano_timer nano/nano_clock nano/nano_interrupt \
               nano/nano_conf nano/nano_query nano/nano_lookup \
               nano/nano_connect \
               nano/nano_sync nano/nano_cred nano/nano_pulse nano/nano_fault \
               nano/nano_specret \
               nano/nano_xfer nano/nano_xfer_check nano/nano_xfer_cpy \
               nano/nano_xfer_len nano/nano_xfer_msg nano/nano_xfer_pulse \
               nano/nano_message nano/nano_debug nano/nano_misc \
               nano/nano_trace

KER_KEXT_SRC = kext/kerext_bind kext/kerext_process kext/kerext_idle \
               kext/kerext_reboot kext/kerext_misc \
               kext/kerext_page kext/kerext_stack kext/kerext_cache \
               kext/kerext_cpumode kext/kerext_cred kext/kerext_debug \
               kext/kerext_trace kext/kerext_query \
               kext/kerext_nosig_stubs

KER_ALL_SRC = $(KER_SRC) $(KER_NANO_SRC) $(KER_KEXT_SRC)
