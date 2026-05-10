/*
 * init_intrinfo.c — Populate the syspage intrinfo section.
 *
 * Two interrupt controllers:
 *   [0] Timer — S-mode timer interrupt (scause cause=5), 1 vector
 *   [1] PLIC  — external device interrupts (scause cause=9), 128 vectors
 *               PLIC IRQ N maps to interrupt level (32 + N)
 *
 * License: Apache 2.0
 * Copyright (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <startup.h>
#include <startup_proto.h>
#include <cpu_inline.h>
#include <kercpu.h>
#include <plic_regs.h>
#include <paging.h>

#define PLIC_REG(off) \
    ((volatile uint32_t *)((uintptr_t)(plic_base + (unsigned long)(off)) + KERNEL_VIRT_BASE))

/* --- Timer mask/unmask --- */

static int riscv_timer_mask(struct syspage_entry *sp, int vector)
{
    (void)sp;
    (void)vector;
    w_sie(r_sie() & ~SIE_STIE);
    return 0;
}

static int riscv_timer_unmask(struct syspage_entry *sp, int vector)
{
    (void)sp;
    (void)vector;
    if (!kopt.disable_timer)
        w_sie(r_sie() | SIE_STIE);
    return 0;
}

/* --- PLIC mask/unmask --- */

/*
 * PLIC mask/unmask callbacks.
 *
 * The 'vector' parameter from the kernel is a 0-based offset within
 * this intrinfo entry (i.e., the PLIC IRQ number directly).
 * The kernel computes it as: level - level_base.
 */
#define PLIC_VECTOR_BASE    32

/*
 * PLIC mask/unmask strategy — priority-based, matching FreeBSD's
 * sys/riscv/riscv/plic.c (plic_disable_intr / plic_enable_intr).
 *
 * Earlier revisions masked by toggling the per-hart S-enable bit.
 * That failed on real SiFive FU740 silicon: when senable is cleared
 * across the claim→complete window, the gateway can end up stuck in
 * a state where subsequent level assertions of the source are not
 * re-delivered to the previously-enabled harts.  QEMU's PLIC model
 * forgives this; FU740 does not.
 *
 * The priority-based scheme keeps the per-hart enable bits stable
 * for the life of the attachment (set once in unmask, never cleared)
 * and uses the PLIC source-priority register (0 = blocked, 1 = allow)
 * as the mask gate.  complete() continues to work correctly because
 * senable is undisturbed.
 */
static int riscv_plic_mask(struct syspage_entry *sp, int irq)
{
    (void)sp;
    *PLIC_REG(PLIC_OFF_PRIORITY + (unsigned)irq * 4) = 0;
    return 0;
}

static int riscv_plic_unmask(struct syspage_entry *sp, int irq)
{
    extern void plic_complete_deferred(int irq);
    /*
     * Route this IRQ to the OS-active harts (those in
     * hart_ids[0 .. sp->num_cpu)).  Idempotent — already-set bits are
     * a no-op.  Enabling on all physical harts via board_smp_num_cpu()
     * would be wrong: under '-P N' with N less than the physical
     * count the extra harts sit in OpenSBI's halt wfi loop and would
     * swallow the IRQ without dispatching a handler.
     */
    extern unsigned hart_ids[];
    unsigned ncpu = sp->num_cpu;
    for (unsigned i = 0; i < ncpu; i++) {
        unsigned hart = hart_ids[i];
        volatile uint32_t *en = PLIC_REG(PLIC_OFF_SENABLE(hart) + ((unsigned)irq / 32) * 4);
        *en |= 1U << ((unsigned)irq % 32);
    }
    /*
     * FreeBSD-style post-ithread complete: if the trap handler deferred
     * completion for this source (IST model), acknowledge it now, BEFORE
     * raising priority.  The device has been drained by the IST, so the
     * gateway transitions InService→Idle; priority=1 then reopens
     * delivery for the next genuine source assertion — no spurious IRQ.
     *
     * No-op when nothing is outstanding (e.g. first unmask at attach
     * time, or for a kernel-handler source that completes in trap).
     */
    plic_complete_deferred(irq);

    /* Raise priority above the per-hart threshold (0) so the IRQ can fire. */
    *PLIC_REG(PLIC_OFF_PRIORITY + (unsigned)irq * 4) = 1;
    return 0;
}

/* --- Init --- */

void init_intrinfo()
{
    /* Allocate space for 2 intrinfo entries: timer + PLIC */
    set_syspage_section(&lsp.intrinfo, 2 * sizeof(struct intrinfo_entry));
    struct intrinfo_entry *iip = lsp.intrinfo.p;
    memset(iip, 0, 2 * sizeof(*iip));

    /* [0] Timer interrupt */
    iip[0].vector_base    = 5;
    iip[0].num_vectors    = 1;
    iip[0].cascade_vector = ~0U;
    iip[0].mask           = riscv_timer_mask;
    iip[0].unmask         = riscv_timer_unmask;

    /* [1] PLIC — external device interrupts */
    iip[1].vector_base    = PLIC_VECTOR_BASE;
    iip[1].num_vectors    = 128;
    iip[1].cascade_vector = ~0U;
    iip[1].mask           = riscv_plic_mask;
    iip[1].unmask         = riscv_plic_unmask;

    LOGF_I("%s: timer(base=%u,n=%u) plic(base=%u,n=%u)\n",
           __func__,
           iip[0].vector_base, iip[0].num_vectors,
           iip[1].vector_base, iip[1].num_vectors);
}
