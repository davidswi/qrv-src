/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <stdbool.h>
#include <sys/types.h>
#include <posix_types.h>
#include <arch/cpu_def.h>

#define xfer_setjmp(_env)			_setjmp(_env)
#define xfer_longjmp(_env, _ret, _regs)		_longjmp(_env, _ret)

/*
 * KARGSLOT: each syscall argument occupies exactly one 64-bit register
 * slot.  On ILP32 a uint32_t filler was enough, but on LP64 that
 * over-pads pointer arguments (8 bytes + 4 filler = 12, rounds to 16).
 * Using an anonymous union forces every slot to be exactly 8 bytes
 * regardless of the argument type.
 */
#define _KSLOT2(line, arg)	union { arg; uint64_t _slot##line; }
#define _KSLOT1(line, arg)	_KSLOT2(line, arg)
#define KARGSLOT( arg )		_KSLOT1(__LINE__, arg)

#define REGIP(reg)		((reg)->pc)
#define REGSP(reg)		((reg)->gpr[RISCV_REG_SP])
#define SETREGIP(reg,v)		(REGIP(reg) = (uintptr_t)(v))
#define SETREGSP(reg,v)		(REGSP(reg) = (uintptr_t)(v))

#define REGSTATUS(reg)		((reg)->gpr[RISCV_REG_A0])
#define REGTYPE(reg)		((reg)->gpr[RISCV_REG_A7])
#define SETREGSTATUS(reg,v)	(REGSTATUS(reg) = (uintptr_t)(v))
#define SETREGTYPE(reg,v)	(REGTYPE(reg) = (uintptr_t)(v))


#define SETKIP_FUNC(thp,v)	cpu_invoke_func(thp, (uintptr_t)v)

#define KER_ENTRY_SIZE		4	/* size of kernel entry opcode */
/*
 * KERERR_SKIPAHEAD: PC increment applied by kererr() on error.
 *
 * The QNX design assumed a specific libc wrapper layout where the
 * instructions after `ecall` were two "error handling" instructions
 * that the kernel could skip over on success, effectively using the
 * sign of the return value to drive control flow.  Our libc wrappers
 * (__scN in lib/libc/riscv/syscalls.c) are C functions that simply
 * return a0 — there is nothing to skip.  Advancing the PC here would
 * jump past the function epilogue and run garbage.
 *
 * Set to 0 so kererr() only sets the status & flag; callers check
 * the negative return value and branch in software.
 */
#define KERERR_SKIPAHEAD	0

/*
 * Convert physical address to pointer value and vice-versa when in a
 * physical memory model. Identity mapping for standalone kernel test.
 */
#define PHYS_TO_PTR(phys)		((void *)((uintptr_t)(phys) + KERNEL_VIRT_BASE))
#define PTR_TO_PHYS(ptr)		((uintptr_t)(ptr) - KERNEL_VIRT_BASE)


/*
 * Memory probes — simple volatile access for physical mode.
 * In the future, these should handle faults properly.
 */
#define rd_probe_1(ptr)	({ __attribute__((unused)) uint32_t dummy = *(const volatile uint32_t *)(ptr); })

inline static void rd_probe_num(const void *loc, int num) {
    const volatile uint32_t *p = (const volatile uint32_t *)loc;
    for (int i = 0; i < num; i++) {
        __attribute__((unused)) uint32_t dummy = p[i];
    }
}

inline static void wr_probe_1(void *loc) {
    volatile uint32_t *p = (volatile uint32_t *)loc;
    *p = *p;
}

inline static void wr_probe_num(void *loc, int num) {
    volatile uint32_t *p = (volatile uint32_t *)loc;
    for (int i = 0; i < num; i++) {
        p[i] = p[i];
    }
}

/*
 * No arch-specific storage for these — let kexterns.c define them.
 * Can be overridden later for SMP per-CPU optimization.
 */
/* HAVE_ACTIVES_STORAGE  — not defined, use kexterns default */
/* HAVE_KERSTACK_STORAGE — not defined, use kexterns default */
/* HAVE_INKERNEL_STORAGE — not defined, use kexterns default */

#define INKERNEL_BITS_SHIFT	8

#if CONFIG_PROCESSORS_MAX > 1

/*
 * get_cpunum — return the RISC-V hart ID of the CPU we are running on.
 *
 * The value is NOT a sequential 0..N-1 index.  It is the hardware hart
 * identifier assigned by the platform (e.g. QEMU virt may boot on
 * hart 3 even with -smp 1).  All per-CPU arrays (actives[], cpupageptr[],
 * ker_stack[], etc.) are indexed by hart ID.  Code that iterates over
 * all CPUs must use hart_ids[0..num_processors-1] for indirection.
 *
 * Implementation: in S-mode, tp = kernel TLS.  TLS.__reserved2[0]
 * (offset 88) holds the cpupage pointer.  cpupage->cpu (offset 24)
 * stores the hart ID.  Two loads: tp → cpupage → cpu.
 */
static inline unsigned get_cpunum(void)
{
#if CONFIG_PROCESSORS_MAX > 1
    uint64_t cpupage, val;
    __asm__ volatile(
        "ld %0, 88(tp)\n"       /* cpupage = TLS->__reserved2[0] */
        "ld %1, 24(%0)"         /* val = cpupage->cpu */
        : "=&r"(cpupage), "=r"(val));
    return (unsigned)val;
#else
    return 0;
#endif
}

/*
 * INKERNEL constants needed by acquire_kernel and am_inkernel below.
 * Authoritative definitions are in kermacros.h (included later),
 * but kercpu.h is included first in externs.h.
 */
#define _INKERNEL_INTRMASK  ((1u << INKERNEL_BITS_SHIFT) - 1)
#define _INKERNEL_NOW       (0x0008u << INKERNEL_BITS_SHIFT)

static inline bool am_inkernel(void)
{
    extern volatile unsigned inkernel;
    unsigned val = inkernel;
    /*
     * Check if THIS CPU owns the kernel.  The inkernel variable holds
     * the owner CPU in byte 3 (bits 24-31) and flags in byte 1.
     * If INKERNEL_NOW is not set, nobody is in the kernel.
     * If it IS set, compare the owner CPU with our CPU number.
     */
    if (!(val & _INKERNEL_NOW))
        return false;
    return (val >> 24) == get_cpunum();
}

#define bitset_inkernel(bits)	atomic_set(&inkernel, bits)
#define bitclr_inkernel(bits)	atomic_clr(&inkernel, bits)

/*
 * SMP kernel serialization — QNX-style inkernel protocol.
 *
 * The global `inkernel` variable is the serialization primitive.
 * Layout (little-endian, INKERNEL_BITS_SHIFT=8):
 *   byte 0 (bits 0-7):   interrupt nesting depth (INKERNEL_INTRMASK)
 *   byte 1 (bits 8-15):  flags (EXIT, SPECRET, LOCK, NOW)
 *   byte 2 (bits 16-23): reserved
 *   byte 3 (bits 24-31): CPU number of kernel owner
 *
 * Only one CPU can hold the kernel at a time (INKERNEL_NOW).
 * Same-CPU re-entry is allowed (nested kernel calls).
 *
 * acquire_kernel() uses LR/SC (analogous to MIPS LL/SC, x86 CMPXCHG)
 * to atomically claim ownership.
 *
 * release_kernel() clears the flags byte (byte 1) with a single
 * byte store + fence, matching MIPS `sb zero, inkernel+1; sync`.
 *
 * Reference: openqnx/trunk/services/system/ker/mips/kernel.S
 *            (usr_acquire_kernel / sys_acquire_kernel, lines 3428-3478)
 */

/*
 * acquire_kernel — claim the kernel for this CPU.
 *
 * bits: flags to set (typically INKERNEL_NOW | INKERNEL_LOCK).
 * Returns: previous value of inkernel (for nested restore).
 *
 * If another CPU holds the kernel (INKERNEL_NOW set, different CPU
 * in bits 24-31), spins until released.  Same-CPU re-entry succeeds
 * immediately (for nested kernel calls from __Ring0, etc.).
 *
 * Uses RISC-V LR.W/SC.W with acquire/release ordering.
 */
static inline unsigned acquire_kernel(unsigned bits)
{
    extern volatile unsigned inkernel;
    extern unsigned _smp_cmpxchg(volatile unsigned *, unsigned, unsigned);
    unsigned old, new_val;
    unsigned cpu = get_cpunum();
    unsigned cpu_field = cpu << 24;

    for (;;) {
        old = inkernel;

        if ((old & _INKERNEL_NOW) && ((old >> 24) != cpu)) {
            /* Another CPU holds the kernel — spin */
            __asm__ volatile("" ::: "memory");
            continue;
        }

        /* Preserve interrupt depth (byte 0), set flags + CPU */
        new_val = (old & _INKERNEL_INTRMASK) | bits | cpu_field;

        /*
         * Disable interrupts around the CAS — on RISC-V, any trap
         * between LR and SC invalidates the reservation.  With the
         * timer running at 1000 Hz on QEMU, interrupts can fire
         * frequently enough to prevent SC from ever succeeding.
         * Matches MIPS: CLI before the LL/SC, STI in the spin loop.
         */
        __asm__ volatile("csrc sstatus, %0" :: "r"(1UL << 1) : "memory");

        if (_smp_cmpxchg(&inkernel, old, new_val) == old) {
            __asm__ volatile("csrs sstatus, %0" :: "r"(1UL << 1) : "memory");
            break;
        }

        __asm__ volatile("csrs sstatus, %0" :: "r"(1UL << 1) : "memory");
    }

    return old;
}

/*
 * set_inkernel_flags — set flags byte (byte 1) of inkernel without
 * touching the CPU owner (byte 3) or interrupt depth (byte 0).
 *
 * Matches MIPS NEW_INKERNEL_BITS: `sb reg, inkernel+1; sync`
 *
 * Use this in __ker_exit instead of set_inkernel() — set_inkernel
 * overwrites all 4 bytes and destroys the CPU number set by
 * acquire_kernel.
 */
static inline void set_inkernel_flags(unsigned flags)
{
    extern volatile unsigned inkernel;
    *(volatile uint8_t *)((uintptr_t)&inkernel + 1) = (uint8_t)(flags >> INKERNEL_BITS_SHIFT);
    __asm__ volatile("fence rw, rw" ::: "memory");
}

/*
 * release_kernel — release kernel ownership.
 *
 * Clears the flags byte (byte 1) which contains INKERNEL_NOW,
 * INKERNEL_LOCK, INKERNEL_EXIT, INKERNEL_SPECRET.  The CPU number
 * in byte 3 becomes stale but is ignored since INKERNEL_NOW is clear.
 *
 * This is a single byte store — atomic on RISC-V, and will cause
 * any pending LR reservation on `inkernel` to fail (correct behavior:
 * the acquiring CPU retries and sees INKERNEL_NOW is now clear).
 *
 * Matches MIPS: `sb zero, inkernel+1; sync`
 */
static inline void release_kernel(void)
{
    extern volatile unsigned inkernel;
    *(volatile uint8_t *)((uintptr_t)&inkernel + 1) = 0;
    __asm__ volatile("fence rw, rw" ::: "memory");
}

#endif /* SMP */

#if !defined(RISCV_CAUSE2SIGMAP_CONST)
#define RISCV_CAUSE2SIGMAP_CONST const
#endif
extern RISCV_CAUSE2SIGMAP_CONST unsigned long __riscv_cause2sig_map[];

/*
 * cpu_set_kernel_tp — set tp to point to this CPU's cpupage.
 * In S-mode, tp always holds &cpupage[cpu].  get_cpunum() reads
 * cpupage->cpu via tp.
 */
static inline void cpu_set_kernel_tp(void *cpupage)
{
    __asm__ volatile("mv tp, %0" :: "r"((uint64_t)(uintptr_t)cpupage));
}

/* Legacy name — kept for boot code that still sets sscratch at early init. */
static inline void cpu_set_sscratch(void *cpupage)
{
    __asm__ volatile("csrw sscratch, %0" :: "r"((uint64_t)(uintptr_t)cpupage));
}

/*
 * CPU_REG_ARG — access the n-th argument register from a saved context.
 * On RISC-V, arguments are in a0-a7 (x10-x17).
 */
#define CPU_REG_ARG(reg, n)     ((reg)->gpr[RISCV_REG_A0 + (n)])

/*
 * CPU_REG_RA — access the return address register from a saved context.
 */
#define CPU_REG_RA(reg)         ((reg)->gpr[RISCV_REG_RA])

/*
 * cpu_console_getc — poll for a character from the platform console.
 */
int cpu_console_getc(void);

/*
 * idle_run_thread — switch to a thread and start running it (never returns).
 */
struct thread_entry;
void __attribute__((noreturn)) idle_run_thread(struct thread_entry *thp);

extern uintptr_t	next_instruction(CPU_REGISTERS *ctx);
