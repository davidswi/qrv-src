/**
 * \brief CPU specific definitions for startup.
 *
 * \license Apache 2.0 (http://www.apache.org/licenses/LICENSE-2.0)
 *
 * \copyright (c) 2008 QNX Software Systems.
 */

#ifndef _RISCV_CPU_STARTUP_H
#define _RISCV_CPU_STARTUP_H

/* Startup runs with MMU off — physical == virtual, no bias */
#define STARTUP_PADDR_BIAS  0

#define RISCV_MAP_SYSPAGE	0xffffffffu	/* Syspage kernel RW */
#define RISCV_MAP_SYSPAGE_RO	0xfffffffeu	/* Syspage/CPUpage user R/O */
#define RISCV_MAP_USER_RX	0xfffffffdu	/* User R+X (kercall trampoline) */
#define RISCV_MAP_NOEXEC	0x80000000u	/* No execute */
#define RISCV_MAP_DEVICE	0x40000000u	/* Memory-mapped I/O */
#define RISCV_MAP_STORDER	0x20000000u	/* Strongly ordered memory (TODO) */
#define RISCV_MAP_NOCACHE	0x10000000u	/* Non-cacheable memory */

#define CPU_SYSPAGE_TYPE SYSPAGE_RISCV

struct cpu_local_syspage {
    SYSPAGE_SECTION(riscv_cpu);
    SYSPAGE_TYPED_SECTION(paddr_t, pgdir);
};

#define BOOTSTRAPS_RUN_ONE_TO_ONE 1

extern uintptr_t riscv_map(uintptr_t va, paddr_t pa, size_t sz, unsigned flags);

extern void board_cpu_startup(void);

extern int cycles_per_loop;
extern paddr_t startup_base;
extern unsigned startup_size;

#define CPU_COMMON_OPTIONS_STRING ""

#endif
