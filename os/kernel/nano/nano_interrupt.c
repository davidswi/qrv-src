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

#include "externs.h"
#include "kertrace.h"

int rdecl get_interrupt_level(tThread * act, unsigned vector)
{
    unsigned level;
    int cascade;
    unsigned i;
    struct intrinfo_entry *iip;

    if (vector >= QRV_INTR_CLASS_SYNTHETIC && vector <= QRV_HOOK_LAST) {
        //A valid hook routine
        return (HOOK_TO_LEVEL(vector));
    }
    for (;;) {
        iip = intrinfoptr;
        level = 0;
        i = 0;
        for (;;) {
            if (i >= intrinfo_num) {
                /* out of range number */
                if (act != NULL)
                    kererr(act, EINVAL);
                return -1;
            }
            if (vector >= iip->vector_base && vector < (iip->vector_base + iip->num_vectors))
                break;
            level += iip->num_vectors;
            ++i;
            ++iip;
        }
        level += vector - iip->vector_base;
        cascade = interrupt_level[level].cascade_level;
        if (cascade < 0) {
            if ((interrupt_level[level].config & INTR_CONFIG_FLAG_DISALLOWED)
                && alives[0]) {
                if (act != NULL)
                    kererr(act, EINVAL);
                return -1;
            }
            return (int)level;
        }
        //
        // Guy wanted a cascaded interrupt level. Give him the first one
        // of the secondary controller instead.
        //
        vector = interrupt_level[cascade].info->vector_base;
    }
}

static const struct sigevent *dummy_handler(void *dummy, int id)
{
    return NULL;
}

//
// The plus two is because we have to leave the "-1" slot open for error
// reporting.
//
#define NUM_HOOK_RTNS	((QRV_HOOK_LAST+2) & ~QRV_INTR_CLASS_SYNTHETIC)

void rdecl interrupt_init()
{
    unsigned i;
    struct intrinfo_entry *iip;
    unsigned short level_base;
    unsigned num_external_levels;
    tIntrLevel *ilp;

    num_external_levels = 0;
    iip = intrinfoptr;
    for (i = 0; i < intrinfo_num; ++i, ++iip) {
        num_external_levels += iip->num_vectors;
    }
    interrupt_level = _scalloc((num_external_levels + NUM_HOOK_RTNS) * sizeof(*interrupt_level));
    interrupt_level += NUM_HOOK_RTNS;   //Point at first external level

    // Set the mask count of all interrupt levels to one, point at
    // appropriate info entry.
    level_base = 0;
    iip = intrinfoptr;
    for (i = 0; i < num_external_levels; ++i) {
        if (i >= (level_base + iip->num_vectors)) {
            level_base = (unsigned short)(level_base + iip->num_vectors);
            ++iip;
        }
        ilp = &interrupt_level[i];
        ilp->info = iip;
        ilp->cascade_level = -1;
        ilp->level_base = level_base;
        ilp->mask_count = 1;
        ilp->config = (unsigned short)((iip->config != NULL) ? iip->config(_syspage_ptr, iip, (int)(i - level_base)) : 0);
    }
    // Generate the interrupt handlers
    cpu_interrupt_init(num_external_levels);

    // Initialize the cascaded entries
    level_base = 0;
    iip = intrinfoptr;
    for (i = 0; i < intrinfo_num; ++i, ++iip) {
        int level = get_interrupt_level(NULL, iip->cascade_vector);

        if (level != -1) {
            ilp = &interrupt_level[level];
            ilp->cascade_level = (signed short)level_base;
            (void) ilp->info->unmask(_syspage_ptr, (int)(level - ilp->level_base));
            ilp->mask_count = 0;
        }
        level_base = (unsigned short)(level_base + iip->num_vectors);
    }
    for (i = 0; i < num_external_levels; ++i) {
        if (interrupt_level[i].config & INTR_CONFIG_FLAG_PREATTACH) {
            (void) interrupt_attach(i, dummy_handler, NULL, 0);
        }
    }
}

/*
 * interrupt_attach — attach a handler to an interrupt level.
 *
 * Two modes:
 *   handler != NULL: kernel-internal ISR callback (e.g., clock_handler)
 *   handler == NULL: IST model — the calling thread is the handler,
 *                    woken from InterruptWait() when the interrupt fires.
 */
int rdecl
interrupt_attach(unsigned level,
                 const struct sigevent *(*handler)(void *area, int id),
                 void *area, unsigned flags)
{
    tInterrupt *itp;
    tInterrupt **owner;
    tIntrLevel *ilp;
    unsigned count;
    tThread *act = get_active_thread(get_cpunum());
    int id;

    count = 0;
    ilp = &interrupt_level[level];
    owner = &ilp->queue;
    for (;;) {
        itp = *owner;
        if (itp == NULL)
            break;
        ++count;
        owner = &itp->next;
    }
    if (count > INTR_LEVEL_ATTACH_MAX) {
        kererr(act, EAGAIN);
        return -1;
    }
    if (!(flags & QRV_INTR_FLAGS_END)) {
        owner = &ilp->queue;
    }
    if ((itp = object_alloc(act->process, &interrupt_souls)) == NULL) {
        kererr(act, EAGAIN);
        return -1;
    }

    itp->thread = act;
    itp->level = level;
    itp->handler = handler;
    itp->area = area;
    itp->flags = flags;
    cpu_intr_attach(itp, act);

    if ((id = vector_add(&interrupt_vector, itp, 0)) == -1) {
        object_free(act->process, &interrupt_souls, itp);
        kererr(act, EAGAIN);
        return -1;
    }
    itp->id = id;
    act->process->flags |= QRV_FLG_PROC_CHECK_INTR;

    itp->next = *owner;
    *owner = itp;

    if (count == 0 && !(flags & QRV_INTR_FLAGS_NO_UNMASK)) {
        do {
        } while (interrupt_unmask(level, NULL) != 0);
    }
    return id;
}

void rdecl interrupt_detach_entry(tProcess * prp, unsigned index)
{
    tInterrupt *itp;

    lock_kernel();
    // Remove the entry from the interrupt vector.
    if ((itp = vector_rem(&interrupt_vector, index)) == NULL)
        crash();

    // If no more handlers, disable the interrupt.
    // It should be done before removing the itp from the interrupt table
    if ((interrupt_level[itp->level].queue->next == NULL)
        && (interrupt_level[itp->level].queue == itp)) {
#ifdef CONFIG_INSTRUMENTATION
        if (HOOK_TO_LEVEL(QRV_HOOK_TRACE) == itp->level) {
            /*
             * If a tracelogger daemon was attached and was not logging
             * in ringmode, then stop tracing.
             */
            if (!trace_masks.ring_mode) {
                trace_masks.main_flags = 0;
            }
        }
#endif
        (void) interrupt_mask(itp->level, NULL);
        interrupt_level[itp->level].mask_count = 1;
        itp->mask_count = 0;
    } else {
        if (itp->flags & QRV_INTR_FLAGS_TRK_MSK) {
            //If we've been keeping track of how many times an attach point has
            //masked a level, undo those masks now.
            while (itp->mask_count != 0) {
                (void) interrupt_unmask(itp->level, itp);
            }
        }
    }

    // Remove interrupt handler from the interrupt table.
    // NOTE: We're assuming that LINK1_REM is unlinking atomicly
    LINK1_REM(interrupt_level[itp->level].queue, itp, tInterrupt);

    // flush out the interrupt queues to make sure there's nothing pending
    // that's still pointing at the tInterrupt object
    intrevent_flush();

    // Release the interrupt entry.
    // If no handler we also release "area" which points to a kernel
    // allocated sigevent
    if (itp->handler == NULL) {
        _sfree(itp->area, sizeof(struct sigevent));
    }
    object_free(prp, &interrupt_souls, itp);
}

int rdecl interrupt_mask(unsigned level, tInterrupt * itp)
{
    tIntrLevel *ilp;
    int new;

    ilp = &interrupt_level[level];
    CPU_SLOCK_INTR_LOCK(&intr_slock);
    if (itp != NULL) {
        ++itp->mask_count;
    }
    if (ilp->mask_count++ == 0) {
        (void) ilp->info->mask(_syspage_ptr, (int)(level - ilp->level_base));
#if CONFIG_PROCESSORS_MAX > 1
        if (alives[boot_cpunum] && ilp->info->flags & INTR_FLAG_SMP_BROADCAST_MASK) {
            extern unsigned hart_ids[];
            unsigned mycpu = get_cpunum();

            for (unsigned _hi = 0; _hi < num_processors; ++_hi) {
                unsigned h = hart_ids[_hi];
                if (h != mycpu)
                    SENDIPI(h, IPI_INTR_MASK);
            }
        }
#endif
    }
    new = ilp->mask_count;      // snarf before intrs enabled, avoid races
    CPU_SLOCK_INTR_UNLOCK(&intr_slock);
    return (new);
}

int rdecl interrupt_mask_vector(unsigned vector, int id)
{
    int level = get_interrupt_level(NULL, vector);

    if (level == -1)
        return -1;
    return interrupt_mask((unsigned)level, vector_lookup(&interrupt_vector, (unsigned)id));
}

int rdecl interrupt_unmask(unsigned level, tInterrupt * itp)
{
    tIntrLevel *ilp;
    int new;
    ilp = &interrupt_level[level];
    /* don't enable/disable interrupts during kernel initialization */
    if (alives[0]) {
        CPU_SLOCK_INTR_LOCK(&intr_slock);
    }

    if (itp != NULL && itp->mask_count != 0) {
        --itp->mask_count;
    }
    switch (ilp->mask_count) {
    case 0:
        /* already unmasked */
        break;
    case 1:
        (void) ilp->info->unmask(_syspage_ptr, (int)(level - ilp->level_base));
#if CONFIG_PROCESSORS_MAX > 1
        if (alives[boot_cpunum] && ilp->info->flags & INTR_FLAG_SMP_BROADCAST_UNMASK) {
            extern unsigned hart_ids[];
            unsigned mycpu = get_cpunum();

            for (unsigned _hi = 0; _hi < num_processors; ++_hi) {
                unsigned h = hart_ids[_hi];
                if (h != mycpu)
                    SENDIPI(h, IPI_INTR_UNMASK);
            }
        }
#endif
        /* fall through */
    default:
        ilp->mask_count--;
        break;
    }
    new = ilp->mask_count;      // snarf before intrs enabled, avoid races
    /* don't enable/disable interrupts during kernel initialization */
    if (alives[0]) {
        CPU_SLOCK_INTR_UNLOCK(&intr_slock);
    }
    return new;
}

int rdecl interrupt_unmask_vector(unsigned vector, int id)
{
    int level = get_interrupt_level(NULL, vector);

    if (level == -1)
        return -1;
    return interrupt_unmask((unsigned)level, vector_lookup(&interrupt_vector, (unsigned)id));
}
