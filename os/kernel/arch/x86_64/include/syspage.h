#ifndef _X86_64_SYSPAGE_H
#define _X86_64_SYSPAGE_H

#define SYSPAGE_KERNEL_ENTRY struct x86_64_kernel_entry kercall
#define ARCH_SYSPAGE_ENTRY   struct x86_64_syspage_entry x86_64

struct x86_64_cpu_entry {
    _Uint64t (*clock_cycles)(void);
};

struct x86_64_syspage_entry {
    _Uint64t    startup_base;
     unsigned   startup_size;
     syspage_entry_info cpu;
};

struct x86_64_kernel_entry {
    int foo; /* NYI */
};

#endif
