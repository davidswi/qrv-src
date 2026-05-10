/*
 * stall_detector.c — kernel-side watchdog that fires when forward progress
 * (approximated by kprintf output) stops during boot.  Dumps per-CPU active
 * threads and every process/thread state, so a silent deadlock can be
 * localized to a specific pid/tid/blocked-on pair.
 *
 * Arming:  after STALL_ARM_TICKS have elapsed with monotonic kprintf output,
 *          we consider the system "past early boot" and begin watching for
 *          stagnation.
 * Firing:  once armed, if kprintf_seq does not change for STALL_FIRE_TICKS,
 *          fire the dump exactly once, then disarm.
 *
 * Runs from every CPU's clock_handler, before the am_inkernel() bailout,
 * so the watchdog still fires even when the current CPU is stuck in a
 * kernel critical section.  Only kprintf's spinlock is held — never the
 * kernel lock — so the detector keeps working when some other CPU is
 * stuck holding the kernel lock.  Exactly one CPU wins the dump (atomic
 * CAS on `fired`).
 *
 * License: Apache-2.0
 */

#include "externs.h"

#ifdef CONFIG_STALL_DETECTOR

/* Timer rate from Kconfig.  Ticks are boot-CPU ticks. */
#ifndef CONFIG_TIMER_HZ
#define CONFIG_TIMER_HZ 100
#endif

/* Arm once we've seen this many ticks with real progress — ensures early-
 * boot silence (before init script starts daemons) does not trip us.
 * At CONFIG_TIMER_HZ=100 this is ~400 ms of cumulative progress. */
#define STALL_ARM_TICKS   (CONFIG_TIMER_HZ * 4 / 10)

/*
 * Fire after this many ticks of no kprintf output.
 * Successful boot has near-continuous output until the shell prompt,
 * so a gap longer than this signals a real stall.  Raised from 500 ms
 * to 1 s after the 2026-04-22 investigation: a post-prompt shell
 * waiting for input is genuinely silent for 500 ms + very often, and
 * the old threshold produced a stream of false positives that drowned
 * out the only dump class we actually care about.
 */
#define STALL_FIRE_TICKS      (CONFIG_TIMER_HZ)            /* 1 s   */

/*
 * Additionally, only fire if the kernel lock has been held by one
 * single CPU continuously for at least this long.  Benign idle has
 * nobody holding the lock (INKERNEL_NOW=0) so this keeps "waiting
 * for a keystroke" out of the dump entirely.  A real wedge inside a
 * kercall — the class tonight's aspaces_prp/satp bug produces —
 * pegs the owner_cpu field in inkernel for the whole duration of
 * the wedge, so the 1 s check matches it exactly.
 */
#define KERNEL_HELD_TICKS     (CONFIG_TIMER_HZ)            /* 1 s   */

extern volatile unsigned long kprintf_seq;

static unsigned long prev_seq;
static unsigned ticks_since_progress;
static unsigned armed_ticks;
static int armed;
static volatile int fired;

/*
 * Tracking for the "kernel held by one CPU for >= KERNEL_HELD_TICKS"
 * side of the firing condition.  `last_owner` caches the most recent
 * (now_bit << 8) | owner_cpu snapshot of `inkernel`; if the same value
 * persists for KERNEL_HELD_TICKS consecutive ticks we consider the
 * kernel "wedged".  Any change resets the counter.
 */
static unsigned last_owner;
static unsigned kernel_held_ticks;

static const char *state_name(unsigned s)
{
    switch (s) {
    case STATE_DEAD:        return "DEAD";
    case STATE_RUNNING:     return "RUN";
    case STATE_READY:       return "RDY";
    case STATE_STOPPED:     return "STOP";
    case STATE_SEND:        return "SEND";
    case STATE_RECEIVE:     return "RECV";
    case STATE_REPLY:       return "REPLY";
    case STATE_STACK:       return "STACK";
    case STATE_WAITTHREAD:  return "WAITTHR";
    case STATE_WAITPAGE:    return "WAITPG";
    case STATE_SIGSUSPEND:  return "SIGSUSP";
    case STATE_SIGWAITINFO: return "SIGWAIT";
    case STATE_NANOSLEEP:   return "NSLEEP";
    case STATE_MUTEX:       return "MUTEX";
    case STATE_CONDVAR:     return "CONDVAR";
    case STATE_JOIN:        return "JOIN";
    case STATE_INTR:        return "INTR";
    case STATE_SEM:         return "SEM";
    case STATE_WAITCTX:     return "WAITCTX";
    default:                return "???";
    }
}

static void stall_dump(void)
{
    unsigned cpu;
    unsigned pidx;
    extern volatile unsigned inkernel;
    extern volatile unsigned kprintf_slock;
    unsigned ik = inkernel;

    /*
     * Force-release the kprintf spinlock.  If some other CPU is stuck
     * holding it (the most common explanation for "no kprintf output"
     * is someone wedged mid-print), our own kprintf below would spin
     * forever waiting for it — exactly the symptom we're trying to
     * investigate.  Release first, print second.
     */
    __sync_lock_release(&kprintf_slock);

    kprintf("\n!!! STALL DETECTED: no kprintf output for ~%u ms !!!\n",
            (STALL_FIRE_TICKS * 1000u) / CONFIG_TIMER_HZ);
    kprintf("-- inkernel=%x (now=%u, lock=%u, owner_cpu=%u, intrmask=%u) --\n",
            ik,
            !!(ik & _INKERNEL_NOW),
            !!(ik & (_INKERNEL_NOW >> 1)),  /* INKERNEL_LOCK adjacent bit */
            (ik >> 24) & 0xff,
            ik & 0xff);

    kprintf("-- Per-CPU active thread --\n");
    for (cpu = 0; cpu < num_processors; cpu++) {
        tThread *thp = get_active_thread(cpu);
        if (thp == NULL) {
            kprintf("  cpu%u: <none>\n", cpu);
            continue;
        }
        kprintf("  cpu%u: pid=%d tid=%d state=%s(%d) pri=%d runcpu=%u "
                "flags=%x syscall=%d pc=%lx ra=%lx sp=%lx "
                "blocked_on=%p proc=%s\n",
                cpu,
                thp->process ? thp->process->pid : -1,
                thp->tid,
                state_name(thp->state), thp->state,
                thp->priority, thp->runcpu,
                thp->flags, thp->syscall,
                (unsigned long)thp->reg.pc,
                (unsigned long)thp->reg.gpr[1],   /* x1 = ra */
                (unsigned long)thp->reg.gpr[2],   /* x2 = sp */
                thp->blocked_on,
                (thp->process && thp->process->debug_name)
                    ? thp->process->debug_name : "?");
    }

    kprintf("-- All processes & threads --\n");
    for (pidx = 1; pidx < process_vector.nentries; pidx++) {
        tProcess *prp;
        unsigned tid;

        if (!VECP(prp, &process_vector, pidx))
            continue;

        kprintf(" pid=%d name=%s flags=%x nthreads=%u\n",
                prp->pid,
                prp->debug_name ? prp->debug_name : "?",
                prp->flags,
                prp->threads.nentries);

        for (tid = 0; tid < prp->threads.nentries; tid++) {
            tThread *thp;
            if (!VECP(thp, &prp->threads, tid))
                continue;
            kprintf("   tid=%u state=%s(%d) pri=%d runcpu=%u "
                    "flags=%x syscall=%d blocked_on=%p\n",
                    thp->tid,
                    state_name(thp->state), thp->state,
                    thp->priority, thp->runcpu,
                    thp->flags, thp->syscall,
                    thp->blocked_on);
        }
    }
    kprintf("!!! END STALL DUMP !!!\n");
}

/*
 * Called from any CPU's clock_handler, before the am_inkernel() bailout,
 * so it fires even if the boot CPU is stuck inside the kernel.
 *
 * Only one CPU will perform the dump (winner of the atomic fired flag).
 * All counters are global — it doesn't matter which CPU increments them.
 *
 * Two independent conditions must both be satisfied to fire:
 *   1. no kprintf output for STALL_FIRE_TICKS ticks (≥ 1 s), and
 *   2. some CPU has continuously held the kernel lock for
 *      KERNEL_HELD_TICKS ticks (≥ 1 s).
 *
 * The second check is what distinguishes a wedged kernel call from
 * a benign idle shell prompt.  See the comments at the top of this
 * file for the longer rationale.
 */
void stall_detector_tick(void)
{
    extern volatile unsigned inkernel;
    unsigned long seq;
    unsigned ik, owner;

    if (fired)
        return;

    /*
     * Track kernel-held state.  We encode (NOW_bit << 8) | owner_cpu
     * so "nobody holds" (NOW=0) is distinguishable from "CPU 0 holds"
     * and a change of owner resets the counter even if the new owner
     * immediately re-acquires.
     */
    ik = inkernel;
    owner = (ik & _INKERNEL_NOW)
                ? (0x100u | ((ik >> 24) & 0xff))
                : 0u;
    if (owner == 0) {
        kernel_held_ticks = 0;
        last_owner = 0;
    } else if (owner == last_owner) {
        if (kernel_held_ticks < 0xffffffffu)
            kernel_held_ticks++;
    } else {
        last_owner = owner;
        kernel_held_ticks = 1;
    }

    seq = kprintf_seq;
    if (seq != prev_seq) {
        prev_seq = seq;
        ticks_since_progress = 0;
        if (!armed) {
            if (++armed_ticks >= STALL_ARM_TICKS)
                armed = 1;
        }
        return;
    }

    if (!armed)
        return;

    if (++ticks_since_progress < STALL_FIRE_TICKS)
        return;

    /*
     * Both conditions must hold.  If kprintf has been silent for
     * STALL_FIRE_TICKS but the kernel lock isn't being held by a
     * single CPU for at least KERNEL_HELD_TICKS, it's idle, not a
     * wedge — don't spam the log.
     */
    if (kernel_held_ticks < KERNEL_HELD_TICKS)
        return;

    /* Claim the dump: only one CPU wins.  Use GCC atomic to race-
     * safely transition fired 0 -> 1. */
    if (__sync_bool_compare_and_swap(&fired, 0, 1)) {
        stall_dump();
    }
}

#endif /* CONFIG_STALL_DETECTOR */
