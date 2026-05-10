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

#define RESCHED_TIMESLICE 0x1   /* Timeslice is exhausted */
#define RESCHED_SCHEDULE  0x2   /* Scheduling parameters changed globally */
#define RESCHED_THREAD    0x4   /* This thread needs to be re-scheduled */

// See clock_start() for details on when we can get rid of these temp
// variables
static volatile uint64_t stable;
volatile uint64_t *nssptr = &stable;

const struct sigevent *clock_handler(void *dummy, int id)
{
    if (kopt.disable_timer) {
        /* --disable-timer verification — this must not fire. */
        kprintf("!!! clock_handler fired on cpu %u — disable-timer leak !!!\n",
                get_cpunum());
        crash();
    }
    tQtime *qtp = qtimeptr;
    unsigned my_cpu;
    unsigned int my_inkernel;
    int hi_pri;
    unsigned reschedl;
    unsigned preempt_prio;
    // If the hardware doesn't keep a free-running timer or automatically
    // re-arm the interrupt, the startup code will set the timer_reload
    // callout address to non-NULL. Silly way to design the system, since
    // the routine will have to deal with clock skew, but there you go.
    // The kernel debugger also grabs this and points it to code within
    // itself when it's present - it's used for check for async stop
    // requests.
    if (!arch_timer_reload(qtp))
            return NULL;

    /*
     * Stall detector runs before the am_inkernel() bailout so a hang
     * with the current CPU holding the kernel lock is still caught.
     * It uses only kprintf's spinlock — does not touch kernel state.
     */
    stall_detector_tick();

    /*
     * If THIS CPU holds the kernel, bail out.  The timer interrupt
     * shares the kernel stack with the interrupted kernel call —
     * same-CPU reentrancy would corrupt the stack frame.
     */
    if (am_inkernel())
        return NULL;

#if defined(CONFIG_COUNT_CYCLES)
    CONFIG_COUNT_CYCLES(qtp->timer_load, &cycles);
#endif

    reschedl = 0;
    if (ss_replenish_list && ss_replenish_time <= (qtp->nsec + qtp->nsec_inc)) {
        reschedl |= RESCHED_SCHEDULE;
    }

    my_cpu = get_cpunum();
    my_inkernel = get_inkernel();

    if (scheduler_tick_hook) {
        if (scheduler_tick_hook()) {
            reschedl |= RESCHED_SCHEDULE;
        }
        hi_pri = NUM_PRI;
    } else {
        tDispatch *dpp0 = procnto_prp ? procnto_prp->default_dpp : NULL;
        hi_pri = dpp0 ? DISPATCH_HIGHEST_PRI(dpp0) : 0;
    }

    preempt_prio = 0;

    /*
     * Per-CPU thread accounting.  On RISC-V each hart has its own
     * independent timer (mtimecmp via sbi_set_timer), so each CPU
     * handles only its own active thread.  No cross-CPU access —
     * eliminates the ticker_preamble/ticker_using protocol and the
     * SMP corruption where kernel pointers leaked into remote
     * threads' act->reg.
     */
    {
        tThread *act = get_active_thread(my_cpu);
        if (act && act->state == STATE_RUNNING) {

            act->running_time += qtp->nsec_inc;
            act->process->running_time += qtp->nsec_inc;

            if (kerop_clock_handler_hook != NULL) {
                kerop_clock_handler_hook(act);
            }

            if ((my_inkernel & INKERNEL_NOW)
                && ((act->process->pid != SYSMGR_PID)
                    || (act->tid >= num_processors))) {
                act->process->system_time += qtp->nsec_inc;
            }

            RR_ADD_FULLTICK(act);

            reschedl &= ~(unsigned)(RESCHED_THREAD | RESCHED_TIMESLICE);

            if (act->policy == SCHED_SPORADIC && act->schedinfo.ss_info->org_priority == 0) {
                act->schedinfo.ss_info->consumed += qtp->nsec_inc;
                if (act->schedinfo.ss_info->curr_budget <= qtp->nsec_inc) {
                    reschedl |= RESCHED_SCHEDULE;
                    act->schedinfo.ss_info->curr_budget = 0;
                } else {
                    act->schedinfo.ss_info->curr_budget -= qtp->nsec_inc;
                }
            }

            if (!kopt.nopreempt && IS_SCHED_RR(act)) {
                if (act->schedinfo.rr_ticks >= RR_MAXTICKS) {
                    reschedl |= RESCHED_TIMESLICE;
                } else if (hi_pri >= act->priority) {
                    reschedl |= RESCHED_TIMESLICE;
                }
            }

            if (reschedl) {
                if ((reschedl & RESCHED_TIMESLICE) && hi_pri >= act->priority) {
                    switch (act->policy) {
                    case SCHED_RR:
                    case SCHED_OTHER:
                        reschedl |= RESCHED_THREAD;
                        break;
                    default:
                        break;
                    }
                }

                if ((reschedl & (RESCHED_SCHEDULE | RESCHED_THREAD)) ||
                    (act->process->max_cpu_time != 0 &&
                     act->process->running_time >= act->process->max_cpu_time)) {

                    if (clock_handler_hook_for_ts_preemption) {
                        clock_handler_hook_for_ts_preemption(act, reschedl);
                    }

                    if ((my_inkernel & INKERNEL_NOW) && (preempt_prio <= act->priority)) {
                        preempt_prio = act->priority;
                    }
                    atomic_set((unsigned *) &act->async_flags, QRV_ATF_TIMESLICE);
                }
            }
        }
    }

    /* Global time update — only on boot CPU to avoid double-counting */
    if (my_cpu == boot_cpunum) {
        qtp->nsec += qtp->nsec_inc;
        MEM_BARRIER_WR();

        if (qtp->adjust.tick_count) {
            qtp->nsec_tod_adjust += (unsigned long)qtp->adjust.tick_nsec_inc;
            if (--qtp->adjust.tick_count == 0) {
                qtp->adjust.tick_nsec_inc = 0;
            }
            MEM_BARRIER_WR();
        }

        *nssptr = qtp->nsec;

        /* timer_expiry modifies global timer queue — skip if kernel
         * is active on any CPU (timer queue may be mid-modification) */
        if (!(my_inkernel & INKERNEL_NOW))
            timer_expiry(qtp);
    }

    if (preempt_prio > 0) {
        intrevent_preemption(preempt_prio + 1);
    }
    return NULL;
}


void rdecl snap_time_wakeup(void)
{
    tQtime *qtp = qtimeptr;
    tInterrupt *itp;

    if ((itp = interrupt_level[HOOK_TO_LEVEL(QRV_HOOK_IDLE)].queue)) {
        tThread *thp;

        thp = itp->thread;
        if (thp->aspace_prp != NULL && thp->aspace_prp != aspaces_prp[get_cpunum()]) {
            memmgr.aspace(thp->aspace_prp, &aspaces_prp[get_cpunum()]);
        }
        hook_idle(NULL, qtp, itp);
    }
}

//
// Get the current time.
//
// If the current nsec == -1 then power management has shut down the
// clock interrupt. In this case we invoke the power management callout
// to load the current time from somewhere (rtc on a PC) and re-enable
// the clock interrupt.
//
void rdecl snap_time(uint64_t * tsp, int incl_tod)
{
    tQtime *qtp = qtimeptr;
    uint64_t adjust;

    do {
        *tsp = qtp->nsec;
        if (*tsp == (uint64_t) - 1) {
            snap_time_wakeup();
        }
        adjust = qtp->nsec_tod_adjust;
        //Try again if the time has changed under our feet.
    } while (*tsp != *nssptr);
    if (incl_tod) {
        *tsp += adjust;
    }
}

static unsigned long muldiv(unsigned long val, unsigned long mul,
                            unsigned long div)
{
    return ((uint64_t)val * mul) / div;
}

#define NANO_SCALE	(-9)

static unsigned long scale_factor(int factor)
{
    unsigned long scale = 1;

    while (factor != 0) {
        scale *= 10;
        --factor;
    }
    return (scale);
}

void rdecl clock_resolution(unsigned long nsec)
{
    tQtime *qtp = qtimeptr;
    unsigned long scale;
    unsigned long timer_load;

    if ((qtp->flags & QTIME_FLAG_TIMER_ON_CPU0) && (get_cpunum() != 0)) {
        // Force the load on CPU 0. Ends up invoking 'clock_load()' down
        // below.
        qtp->nsec_inc = nsec;
        SENDIPI(0, IPI_CLOCK_LOAD);
    } else {
        nsec += 1;              // Correct for rounding error on an exact specification.

        if (qtp->timer_scale < NANO_SCALE) {
            scale = scale_factor((int)(NANO_SCALE - qtp->timer_scale));
            timer_load = muldiv(nsec, scale, qtp->timer_rate);
        } else {
            scale = scale_factor((int)(qtp->timer_scale - NANO_SCALE));
            timer_load = nsec / (qtp->timer_rate * scale);
            if (timer_load == 0)
                timer_load = 1;
        }
        qtp->timer_load = timer_load;
        arch_timer_load(qtp);

        /* The timer_load routine may adjust qtp->timer_load */
        if (qtp->timer_scale < NANO_SCALE) {
            nsec = muldiv(qtp->timer_load, qtp->timer_rate, scale);
        } else {
            nsec = qtp->timer_load * (qtp->timer_rate * scale);
        }

        // Disable any adjustment in effect.
        INTR_LOCK(&clock_slock);
        qtp->adjust.tick_count = 0;
        qtp->adjust.tick_nsec_inc = 0;

        INTR_UNLOCK(&clock_slock);

        // Load the new resolution
        qtp->nsec_inc = nsec;

        // If the calculated tick interval has been rounded down to less than
        // what the user would be allowed to set in ClockPeriod(), lower the
        // allowed minimum so that if the user does a ClockPeriod(), saves the
        // clock tick, sets a new one and then restores to the old value,
        // it all works.
        if (nsec < tick_minimum)
            tick_minimum = nsec;
    }
}

//
// Used when the timer hardware is CPU specific and we have to force
// a load on CPU0 with an IPI_CLOCK_LOAD. The 'nsec_inc' value was already
// set by a previous clock_resolution() call.
//
void rdecl clock_load()
{
    clock_resolution(qtimeptr->nsec_inc);
}

static void kerext_clock_start(void *data)
{
    int level;
    int id;

    level = get_interrupt_level(NULL, (unsigned) qtimeptr->intr);
    if (level < 0) {
        kprintf("Illegal clock intr\n");
        crash();
    }
    lock_kernel();
    id = interrupt_attach((unsigned)level, &clock_handler, 0, QRV_INTR_FLAGS_PROCESS);
    if (id >= 0) {
        clock_isr = vector_lookup(&interrupt_vector, (unsigned)id);
        SETKSTATUS(get_active_thread(get_cpunum()), 0);
        clock_resolution(*(unsigned long *) data);
        timer_period();
    }
}


void clock_start(unsigned long nsec)
{
    // Tell outside users that they should be looking at the nsec_stable field
    if (_syspage_ptr->qtime.entry_size >=
        (offsetof(struct qtime_entry, nsec_stable) + sizeof(uint64_t))) {
        qtimeptr->flags |= QTIME_FLAG_CHECK_STABLE;
        nssptr = &qtimeptr->nsec_stable;
    } else {
        // After a suitable period of time, we can assume (or crash if not)
        // new startups that have allocated the bigger struct qtime_entry.
        // After that, the nssptr variable can be removed and uses of
        // it can be replaced with qtimeptr->nsec_stable. 2008/08/18
    }
    if (qtimeptr->flags & QTIME_FLAG_TIMER_ON_CPU0) {
        // Make sure we do the operation on CPU0
        (void) ThreadCtl(QRV_TCTL_RUNMASK, (void *) 1);
    }
    if (__Ring0(kerext_clock_start, &nsec) < 0) {
        kprintf("clock intr failure (%d)\n", errno);
        crash();
    }
    if (qtimeptr->flags & QTIME_FLAG_TIMER_ON_CPU0) {
        // We can run on any CPU again
        (void) ThreadCtl(QRV_TCTL_RUNMASK, (void *)(uintptr_t)LEGAL_CPU_BITMASK);
    }
}
