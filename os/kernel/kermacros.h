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

/*
 * Macros that are private to the kernel itself.
 *
 * SMP kernel serialization uses the global `inkernel` variable as both
 * state tracker and mutex, following the original QNX design.
 * See arch/<cpu>/include/kercpu.h for acquire_kernel() / release_kernel().
 */

/* ---------------------------------------------------------------- */
/* Process / message IDs                                            */
/* ---------------------------------------------------------------- */

#define PID_MASK                0xfff
#define PINDEX(pid)             ((pid) & PID_MASK)

#define MTINDEX(mid)            ((unsigned)(mid) >> 16)
#define MCINDEX(mid)            ((unsigned)(mid) & 0xffff)

/* ---------------------------------------------------------------- */
/* Scheduler dispatching                                            */
/* ---------------------------------------------------------------- */

#define DISPATCH_THP(dpp, pri)  (tThread *)((dpp)->ready[pri].head)
#define DISPATCH_LST(dpp, pri)  ((dpp)->ready[pri])

#if NUM_PRI <= 8

#define DISPATCH_HIGHEST_PRI(dpp)   (byte_log2[(dpp)->lo])
#define DISPATCH_ISSET(dpp, pri)    ((dpp)->lo & (1 << pri))
#define DISPATCH_SET(dpp, thp)      { (dpp)->lo |= 1 << (thp)->priority; }
#define DISPATCH_CLR(dpp, thp)      { (dpp)->lo &= ~(1 << (thp)->priority); }

#elif NUM_PRI <= 8 * 8

#define DISPATCH_HI(dpp)            byte_log2[(dpp)->hi]
#define DISPATCH_LO(dpp)            byte_log2[(dpp)->lo[DISPATCH_HI(dpp)]]
#define DISPATCH_HIGHEST_PRI(dpp)   ((DISPATCH_HI(dpp) << 3) | DISPATCH_LO(dpp))
#define DISPATCH_ISSET(dpp, pri)    ((dpp)->lo[pri >> 3] & (1 << (pri & 7)))

#define DISPATCH_SET(dpp, thp)      {                                       \
        register unsigned hi = (thp)->priority >> 3;                        \
        (dpp)->hi      |= 1 << hi;                                          \
        (dpp)->lo[hi]  |= 1 << ((thp)->priority & 7);                       \
    }

#define DISPATCH_CLR(dpp, thp)      {                                       \
        register unsigned hi = (thp)->priority >> 3;                        \
        if (((dpp)->lo[hi] &= ~(1 << ((thp)->priority & 7))) == 0)          \
            (dpp)->hi &= ~(1 << hi);                                        \
    }

#elif NUM_PRI <= 8 * 8 * 8

#define DISPATCH_HI(dpp)            byte_log2[(dpp)->hi]
#define DISPATCH_MID(dpp)           byte_log2[(dpp)->mid[DISPATCH_HI(dpp)]]
#define DISPATCH_LO(dpp)            byte_log2[(dpp)->lo[DISPATCH_HI(dpp)][DISPATCH_MID(dpp)]]
#define DISPATCH_HIGHEST_PRI(dpp)   ((DISPATCH_HI(dpp) << 6) |              \
                                     (DISPATCH_MID(dpp) << 3) |             \
                                     DISPATCH_LO(dpp))
#define DISPATCH_ISSET(dpp, pri)    ((dpp)->lo[pri >> 6][(pri >> 3) & 7] &  \
                                     (1 << (pri & 7)))

#define DISPATCH_SET(dpp, thp)      {                                       \
        register unsigned hi  = (thp)->priority >> 6;                       \
        register unsigned mid = ((thp)->priority >> 3) & 7;                 \
        (dpp)->hi           |= 1 << hi;                                     \
        (dpp)->mid[hi]      |= 1 << mid;                                    \
        (dpp)->lo[hi][mid]  |= 1 << ((thp)->priority & 7);                  \
    }

#define DISPATCH_CLR(dpp, thp)      {                                       \
        register unsigned hi  = (thp)->priority >> 6;                       \
        register unsigned mid = ((thp)->priority >> 3) & 7;                 \
        if (((dpp)->lo[hi][mid] &=                                          \
                (uint8_t)~(1u << ((thp)->priority & 7))) == 0)              \
            if (((dpp)->mid[hi] &= (uint8_t)~(1u << mid)) == 0)             \
                (dpp)->hi &= (uint8_t)~(1u << hi);                          \
    }

#else
#error NUM_PRI too high
#endif

/* ---------------------------------------------------------------- */
/* Bit sets                                                         */
/*                                                                  */
/* Signal macros removed — signal subsystem eliminated.             */
/* Bit-test macros retained for fltset_t (debugger fault sets).     */
/* ---------------------------------------------------------------- */

#define BITSET_INDEX(n)         (((n) - 1) >> 5)
#define BITSET_BIT(n)           (1u << (((n) - 1) & 0x1f))
#define BITSET_TST(set, n)      ((set).bits[BITSET_INDEX(n)] & BITSET_BIT(n))

/* ---------------------------------------------------------------- */
/* Vectors                                                          */
/* ---------------------------------------------------------------- */

#define VECP(ptr, vec, index)   (((uintptr_t)((ptr) = (vec)->vector[index]) & 3) \
                                    ? NULL : (ptr))
#define VECP2(ptr, vec, index)  (((uintptr_t)((ptr) = (vec)->vector[index]) & 1) \
                                    ? NULL : VECAND((ptr), ~3UL))
#define VEC(vec, index)         ((vec)->vector[index])
#define VECAND(ptr, bits)       ((void *)((uintptr_t)(bits) & (uintptr_t)(ptr)))
#define VECOR(ptr, bits)        ((void *)((bits) | (uintptr_t)(ptr)))

/* ---------------------------------------------------------------- */
/* FPU save areas                                                   */
/*                                                                  */
/* Low-order bits of fpudata are overloaded in the SMP case.        */
/* ---------------------------------------------------------------- */

#if PROCESSORS_MAX > 8
#define FPUDATA_CPUMAX          PROCESSORS_MAX
#else
#define FPUDATA_CPUMAX          8
#endif

#define FPUDATA_ALIGN           (FPUDATA_CPUMAX << 1)
#define FPUDATA_MASK            (~(uintptr_t)(FPUDATA_ALIGN - 1))
#define FPUDATA_INUSE(ptr)      ((uintptr_t)ptr & FPUDATA_BUSY)
#define FPUDATA_CPU(ptr)        ((uintptr_t)ptr & FPUDATA_CPUMASK)

#if defined(WANT_SMP_MACROS) || CONFIG_PROCESSORS_MAX > 1
#define FPUDATA_BUSY            (FPUDATA_ALIGN >> 1)
#define FPUDATA_CPUMASK         ((FPUDATA_ALIGN >> 1) - 1)
#define FPUDATA_PTR(ptr)        ((void *)((uintptr_t)ptr & FPUDATA_MASK))
#else
#define FPUDATA_BUSY            0
#define FPUDATA_CPUMASK         0
#define FPUDATA_PTR(ptr)        (ptr)
#endif

/* ---------------------------------------------------------------- */
/* Kernel-call restart / preemption                                 */
/* ---------------------------------------------------------------- */

#define KERCALL_RESTART(act) {                                              \
        lock_kernel();                                                      \
        CRASHCHECK(TYPE_MASK(act->type) != TYPE_THREAD);                    \
        SETKTYPE((act), _TRACE_GETSYSCALL((act)->syscall));                 \
        SETKIP(act, KIP(act) - KER_ENTRY_SIZE);                             \
    }

#define NEED_PREEMPT(act)                                                   \
    (((act)->priority < queued_event_priority) || need_to_run)

/* Preempt a kernel call if necessary */
#define KER_PREEMPT(act, err)                                               \
    if (NEED_PREEMPT(act)) { KERCALL_RESTART(act); return (err); }

#define KEREXT_PREEMPT(act)                                                 \
    if (NEED_PREEMPT(act)) { KERCALL_RESTART(act); return; }

/* Preempt a specret if necessary.  Doesn't consult need_to_run — otherwise
 * we'd never exit specialret(). */
#define SPECRET_PREEMPT(act)                                                \
    if ((act)->priority < queued_event_priority) {                          \
        lock_kernel();                                                      \
        unspecret_kernel();                                                 \
        return;                                                             \
    }

/* Check for an immediate timeout */
#define IMTO(thp, state)                                                    \
    (((thp)->timeout_flags & (1 << (state))) &&                             \
     ((thp)->timeout_flags & QRV_FLG_TIMEOUT_IMMEDIATE))

/* Check for a pending thread cancel */
#define PENDCAN(flags)                                                      \
    (((flags) & (PTHREAD_CANCEL_DISABLE | PTHREAD_CANCEL_PENDING)) ==       \
        PTHREAD_CANCEL_PENDING)

/*
 * Safe TLS flags access: the thread's TLS may be in user address space,
 * which is not accessible from S-mode when the kernel SATP is active.
 * Only dereference TLS if it's in kernel space.
 */
#define TLS_FLAGS_SAFE(thp)                                                 \
    (((uintptr_t)(thp)->un.lcl.tls >= KERNEL_VIRT_BASE) ?                   \
        (thp)->un.lcl.tls->__flags : 0)

/* ---------------------------------------------------------------- */
/* Thread-state bit sets                                            */
/* ---------------------------------------------------------------- */

#define STATE_CANCEL_BITS       ((1 << STATE_SEND)        |                 \
                                 (1 << STATE_RECEIVE)     |                 \
                                 (1 << STATE_REPLY)       |                 \
                                 (1 << STATE_SIGSUSPEND)  |                 \
                                 (1 << STATE_SIGWAITINFO) |                 \
                                 (1 << STATE_NANOSLEEP)   |                 \
                                 (1 << STATE_CONDVAR)     |                 \
                                 (1 << STATE_JOIN)        |                 \
                                 (1 << STATE_INTR)        |                 \
                                 (1 << STATE_SEM))

#define STATE_CANCELABLE(thp)                                               \
    (((1 << (thp)->state) & STATE_CANCEL_BITS) &&                           \
     KTYPE(thp) != __KER_MSG_SENDVNC)

#define STATE_LAZY_RESCHED_BITS                                             \
    ((1 << STATE_REPLY) | (1 << STATE_WAITPAGE) | (1 << STATE_STACK))

#define STATE_LAZY_RESCHED(thp)                                             \
    ((1 << (thp)->state) & STATE_LAZY_RESCHED_BITS)

/* ---------------------------------------------------------------- */
/* Mutex sync_t owner field                                         */
/* ---------------------------------------------------------------- */

#define SYNC_OWNER_BITS(pid, tid)                                           \
    (((unsigned)(pid) << 16 | ((unsigned)(tid) + 1)) & ~QRV_SYNC_WAITING)

#define SYNC_OWNER(thp)                                                     \
    SYNC_OWNER_BITS((thp)->process->pid, (thp)->tid)

#define SYNC_PINDEX(owner)                                                  \
    PINDEX(((unsigned)(owner) & ~QRV_SYNC_WAITING) >> 16)

#define SYNC_TID(owner)         ((int)((unsigned)(owner) & 0xffffU) - 1)

/* ---------------------------------------------------------------- */
/* Soul lists                                                       */
/* ---------------------------------------------------------------- */

#define INITSOUL(a, b, c, d, e) = { 0, a, 0, 0, b, 0, c, c, 0, e, d }

/* ---------------------------------------------------------------- */
/* Access thread register fields                                    */
/* ---------------------------------------------------------------- */

#define KTYPE(thp)              REGTYPE(&(thp)->reg)
#define KSTATUS(thp)            REGSTATUS(&(thp)->reg)
#define KIP(thp)                REGIP(&(thp)->reg)
#define KSP(thp)                REGSP(&(thp)->reg)

#define SETKTYPE(thp, v)        SETREGTYPE(&(thp)->reg, v)
#define SETKSTATUS(thp, v)      SETREGSTATUS(&(thp)->reg, v)
#define SETKSP(thp, v)          SETREGSP(&(thp)->reg, v)
#define SETKIP(thp, v)          SETREGIP(&(thp)->reg, v)

#ifndef SETKIP_FUNC
#define SETKIP_FUNC(thp, v)     SETKIP(thp, v)
#endif

/* ---------------------------------------------------------------- */
/* Thread stack manipulation                                        */
/* ---------------------------------------------------------------- */

#ifdef STACK_GROWS_UP
#define STACK_INIT(bottom, size)                (bottom)
#define STACK_ALLOC(res, new_sp, curr_sp, size)                             \
        (res) = (void *)(curr_sp)),                                         \
        ((new_sp) = ((curr_sp) + (size) + (STACK_ALIGNMENT - 1)) &          \
                    ~(STACK_ALIGNMENT - 1)
#else
#define STACK_INIT(bottom, size)                ((bottom) + (size))
#define STACK_ALLOC(res, new_sp, curr_sp, size)                             \
        ((new_sp) = ((curr_sp) - (size)) & ~(STACK_ALIGNMENT - 1),          \
         (res)    = (void *)(new_sp))
#endif

/* ---------------------------------------------------------------- */
/* Misc kernel helpers                                              */
/* ---------------------------------------------------------------- */

/* Used to force an EOK status on return from a kernel routine */
#define ENOERROR                (-1L)

/* Convert a hook vector number to an interrupt level */
#define HOOK_TO_LEVEL(vector)                                               \
    (-(int)(((vector) + 2) & ~QRV_INTR_CLASS_SYNTHETIC))

/* ---------------------------------------------------------------- */
/* inkernel state manipulation                                      */
/* ---------------------------------------------------------------- */

#ifndef INKERNEL_BITS_SHIFT
#define INKERNEL_BITS_SHIFT     4
#endif

#define INKERNEL_INTRMASK       ((1 << INKERNEL_BITS_SHIFT) - 1)
#define INKERNEL_EXIT           (0x0001 << INKERNEL_BITS_SHIFT)
#define INKERNEL_SPECRET        (0x0002 << INKERNEL_BITS_SHIFT)
#define INKERNEL_LOCK           (0x0004 << INKERNEL_BITS_SHIFT)
#define INKERNEL_NOW            (0x0008 << INKERNEL_BITS_SHIFT)

#if defined(COMPILING_MODULE)
/*
 * When compiling a module we can't use these macros directly — we have
 * to invoke the corresponding functions that live in the kernel proper
 * so the right variant is picked for the running system.  Define the
 * macros such that people get an error message if they try to use them.
 */
#undef am_inkernel
#undef bitset_inkernel
#undef bitclr_inkernel
#define am_inkernel()           use_KerextAmInKernel_when_in_a_module
#define bitset_inkernel()       use_KerextLock_when_in_a_module
#define bitclr_inkernel()       use_KerextUnlock_when_in_a_module
#endif

#if CONFIG_PROCESSORS_MAX > 1 && \
    !(defined(bitset_inkernel) && defined(bitclr_inkernel))
#error bitset_inkernel(), bitclr_inkernel() need overrides when building SMP system
#endif

#ifdef get_inkernel
#define HAVE_INKERNEL_STORAGE   1
#else
#define get_inkernel()          inkernel

/*
 * set_inkernel — restore interrupt depth (byte 0) only.
 *
 * Must NOT overwrite byte 3 (CPU owner) or byte 1 (flags); those are
 * managed exclusively by acquire_kernel / release_kernel.  On single-CPU
 * QNX this was a plain 32-bit store (harmless because owner is always 0);
 * on SMP it corrupts the lock.
 */
#define set_inkernel(val)       (*(volatile uint8_t *)&inkernel = (uint8_t)(val))

/* Full 32-bit write — only for initialization before SMP is active. */
#define set_inkernel_init(val)  (inkernel = (val))
#endif

/*
 * am_inkernel() MUST be provided by arch/<cpu>/include/kercpu.h.
 * It must check both INKERNEL_NOW and the CPU owner field.  The old
 * fallback (get_inkernel() != 0) is WRONG on SMP — it returns true for
 * ANY CPU when any other CPU holds the kernel.
 */

#define ASM_VOLATILIZER         asm volatile ("" ::: "memory")
#ifndef ASM_VOLATILIZER
#define ASM_VOLATILIZER
#endif

#ifndef bitset_inkernel
#define bitset_inkernel(bits)   (set_inkernel(get_inkernel() | (bits)))
#endif
#ifndef bitclr_inkernel
#define bitclr_inkernel(bits)   (set_inkernel(get_inkernel() & ~(bits)))
#endif

#ifndef atomic_order
/*
 * atomic_order() makes sure that the compiler doesn't re-order things
 * across the given statement.  Otherwise we might end up modifying
 * kernel state before we've actually locked the kernel.
 */
#if (defined(__GNUC__) || defined(__ICC))
static __inline__ void __attribute__((__unused__)) atomic_boundary()
{
    asm volatile ("" ::: "memory");
}

#define atomic_order(s)         (atomic_boundary(), (s), atomic_boundary())
#else
#error atomic_order not defined for compiler
#endif
#endif

#define lock_kernel()           (atomic_order(bitset_inkernel(INKERNEL_LOCK)))
#define unlock_kernel()         atomic_order(bitclr_inkernel(INKERNEL_LOCK))
#define specret_kernel()        atomic_order(bitset_inkernel(INKERNEL_SPECRET))
#define unspecret_kernel()      (atomic_order(bitclr_inkernel(INKERNEL_SPECRET)), \
                                 inspecret = 0)

#ifndef CONDITION_CYCLES
#define CONDITION_CYCLES(c)     ((unsigned long)c)
#endif

/* ---------------------------------------------------------------- */
/* Pointer range checks                                             */
/* ---------------------------------------------------------------- */

#ifdef CPU_RD_SYSADDR_OK
#define RD_VERIFY_PTR(thp, p, size)                                         \
    if (!WITHIN_BOUNDARY((uintptr_t)(p),                                    \
                         (uintptr_t)(p) + (size_t)(size),                   \
                         (thp)->process->boundary_addr) &&                  \
        !CPU_RD_SYSADDR_OK((thp), (p), (size)))                             \
        return EFAULT;
#else
#define RD_VERIFY_PTR(thp, p, size)                                         \
    if (!WITHIN_BOUNDARY((uintptr_t)(p),                                    \
                         (uintptr_t)(p) + (size_t)(size),                   \
                         (thp)->process->boundary_addr))                    \
        return EFAULT;
#endif

#define WR_VERIFY_PTR(thp, p, size)                                         \
    if (!WITHIN_BOUNDARY((uintptr_t)(p),                                    \
                         (uintptr_t)(p) + (size_t)(size),                   \
                         (thp)->process->boundary_addr))                    \
        return EFAULT;

#define WR_PROBE_PTR(thp, p, size)                                          \
    (((uintptr_t)(p) + (size_t)(size) >= (uintptr_t)(p)) &&                 \
     WITHIN_BOUNDARY((uintptr_t)(p),                                        \
                     (uintptr_t)(p) + (size_t)(size),                       \
                     (thp)->process->boundary_addr))

#define RD_PROBE_INT(thp, p, num)                                           \
    ((num) == 1 ? rd_probe_1(p) : rd_probe_num((p), (num)))

#define WR_PROBE_INT(thp, p, num)                                           \
    ((num) == 1 ? wr_probe_1(p) : wr_probe_num((p), (num)))

#ifndef WR_PROBE_OPT
#define WR_PROBE_OPT(thp, p, num)
#endif

/* ---------------------------------------------------------------- */
/* Time / force / configuration constants                           */
/* ---------------------------------------------------------------- */

#define QRV_BILLION             1000000000UL
#define QRV_MILLION             1000000UL

/* 0x80000000 — sign bit of a 32-bit unsigned int. */
#define _TOPBIT32               (~0u ^ (~0u >> 1))
#define _FORCE_SET_ERROR        _TOPBIT32
#define _FORCE_KILL_SELF        (_TOPBIT32 >> 1)
#define _FORCE_NO_UNBLOCK       (_TOPBIT32 >> 2)

/*
 * If another _FORCE_* flag is added, be sure to add it to _FORCE_BITS
 * below and make sure that nano_sched.c is recompiled so that we
 * properly mask all these bits off before passing the errno to kererr().
 */
#define _FORCE_BITS             (_FORCE_SET_ERROR | _FORCE_KILL_SELF |      \
                                 _FORCE_NO_UNBLOCK)

/* Smallest ticksize allowed (10 us for now) */
#define QRV_TICKSIZE_MIN        10000
/* Largest ticksize allowed */
#define QRV_TICKSIZE_MAX        (INT_MAX / QRV_RR_INTERVAL_MUL)

#ifdef CONFIG_TIMER_HZ
#define QRV_TICKSIZE_DEFAULT    (1000000000UL / CONFIG_TIMER_HZ)
#else
#define QRV_TICKSIZE_DEFAULT    1000000     /* 1 ms (1000 Hz) */
#endif

/* Default multiplier of ticksize to round-robin interval */
#define QRV_RR_INTERVAL_MUL_DEFAULT 4
/* Actual multiplier of ticksize to round-robin interval */
#define QRV_RR_INTERVAL_MUL     rr_interval_mul

/* Thread name pool object size (not max thread-name length) */
#define THREAD_NAME_FIXED_SIZE  24

#define VECTOR_MAX              (0xffff - 1)

/* Max number of attachers to one particular interrupt level */
#define INTR_LEVEL_ATTACH_MAX   32

/* Maximum count for compressing pulses */
#define _PULSE_COUNT_MAX                                                    \
    ((2U << (sizeof(((struct pulse_entry *)0)->count) * 8 - 1)) - 1U)

/* ---------------------------------------------------------------- */
/* Bits used by xfermsg                                             */
/* ---------------------------------------------------------------- */

#define XFER_SRC_FAULT          0x01
#define XFER_DST_FAULT          0x02

#define XFER_SRC_CHECK          0x01
#define XFER_DST_CHECK          0x02

/* ---------------------------------------------------------------- */
/* Thread internal_flags                                            */
/* ---------------------------------------------------------------- */

#define QRV_ITF_MSG_DELIVERY    0x01U
#define QRV_ITF_MSG_FORCE_RDY   0x02U
#define QRV_ITF_NET_UNBLOCK     0x04U   /* for vthread only */
#define QRV_ITF_SSTEP_SUSPEND   0x08U

/*
 * SPECRET_PENDING: some other thread needs this thread's data for
 * specialret().  It is set for a sending thread when a message or pulse
 * is sent that causes RCVINFO or SHORT_MSG to be set in the receiver's
 * flags.  It is not used when SHORT_MSG is set in a reply, since the
 * thread that receives the reply does not depend on the thread sending
 * the reply.
 */
#define QRV_ITF_SPECRET_PENDING 0x10U

#define QRV_ITF_UNBLOCK_QUEUED  0x40U
#define QRV_ITF_RCVPULSE        0x80U

/* ---------------------------------------------------------------- */
/* Async thread flags (set by the kernel)                           */
/* ---------------------------------------------------------------- */

#define QRV_ATF_TIMESLICE       0x00000001U
#define QRV_ATF_FPUSAVE_ALLOC   0x00000002U
#define QRV_ATF_SMP_RESCHED     0x00000004U
#define QRV_ATF_SMP_EXCEPTION   0x00000008
#define QRV_ATF_WAIT_FOR_KER    0x00000010
#define QRV_ATF_WATCHPOINT      0x00000020
#define QRV_ATF_REGCTX_ALLOC    0x40000000
#define QRV_ATF_FORCED_KERNEL   0x80000000

/* ---------------------------------------------------------------- */
/* xfer handler accessors                                           */
/* ---------------------------------------------------------------- */

#define SET_XFER_HANDLER(handler)   xfer_handlers[get_cpunum()] = handler
#define GET_XFER_HANDLER()          (xfer_handlers[get_cpunum()])

/* ---------------------------------------------------------------- */
/* sync_mutex_lock flags                                            */
/* ---------------------------------------------------------------- */

#define _MUTEXLOCK_FLAGS_NOCEILING  0x1

/* ---------------------------------------------------------------- */
/* Pulse / signal priority flags                                    */
/* ---------------------------------------------------------------- */

#define _PULSE_PRIO_DPP_SHIFT   8
#define _PULSE_PRIO_DPP_MASK    0x00000f00U
#define _PULSE_PRIO_DPP_VALID   0x00001000U
#define _PULSE_PRIO_CRITICAL    0x00002000U
#define _PULSE_PRIO_BOOST       0x00004000U
#define _PULSE_PRIO_REPLACE     0x10000000U
#define _PULSE_PRIO_SIGNAL      0x20000000U
#define _PULSE_PRIO_VTID        0x40000000U
#define _PULSE_PRIO_HEAD        0x80000000U

#define _PULSE_PRIO_PUBLIC_MASK 0xffffU

/* ---------------------------------------------------------------- */
/* Round-robin scheduling                                           */
/* ---------------------------------------------------------------- */

#define RR_MAXTICKS             (QRV_RR_INTERVAL_MUL * 2)
#define RR_FULLTICK             (2)
#define RR_PREEMPT_TICK         (1)

#define IS_SCHED_RR(thp)                                                    \
    (((thp)->policy == SCHED_RR) || ((thp)->policy == SCHED_OTHER))

#define RR_ADD_FULLTICK(thp)                                                \
    if (IS_SCHED_RR((thp))) {                                               \
        (thp)->schedinfo.rr_ticks =                                         \
            ((thp)->schedinfo.rr_ticks <= (RR_MAXTICKS - RR_FULLTICK))      \
                ? (thp)->schedinfo.rr_ticks + RR_FULLTICK                   \
                : RR_MAXTICKS;                                              \
    }

#define RR_ADD_PREEMPT_TICK(thp)                                            \
    if (IS_SCHED_RR((thp))) {                                               \
        (thp)->schedinfo.rr_ticks =                                         \
            ((thp)->schedinfo.rr_ticks <= (RR_MAXTICKS - RR_PREEMPT_TICK))  \
                ? (thp)->schedinfo.rr_ticks + RR_PREEMPT_TICK               \
                : RR_MAXTICKS;                                              \
    }

#define RR_RESET_TICK(thp)                                                  \
    if (IS_SCHED_RR((thp))) { (thp)->schedinfo.rr_ticks = 0; }

#define RR_GET_TICKS(thp)       ((thp)->schedinfo.rr_ticks)

/* ---------------------------------------------------------------- */
/* Sporadic scheduling                                              */
/* ---------------------------------------------------------------- */

#define IS_SCHED_SS(thp)        ((thp)->policy == SCHED_SPORADIC)

/*
 * Note the running time for this thread.  This may cause a call to
 * adjust priority, dropping the priority of the thread, so only call it
 * when the actives are stable and thp is on the appropriate priority
 * list.  This call will only adjust the priority of the specified
 * thread downward.
 */
#define SS_STOP_RUNNING(thp, preempted)                                     \
    if (IS_SCHED_SS((thp))) { sched_ss_block((thp), (preempted)); }

/*
 * Note the time that this thread was first made ready/running.  This
 * is used for scheduling the replenishment operations later.
 */
#define SS_MARK_ACTIVATION(thp)                                             \
    if (IS_SCHED_SS((thp))) { sched_ss_queue((thp)); }

/*
 * Since the scheduler can be entered from many points, this macro
 * allows us to check whether the SS thread specified has expired.
 * This call could drop the priority of the thread; any actual code
 * should only execute when the caller is coming through from the
 * interrupt handler, since that is the only place where curr_budget
 * is zero'd at high priority.
 */
#define SS_CHECK_EXPIRY(thp)                                                \
    if (IS_SCHED_SS((thp)) &&                                               \
        (thp)->schedinfo.ss_info->curr_budget == 0 &&                       \
        (thp)->schedinfo.ss_info->org_priority == 0) {                      \
        sched_ss_update((thp),                                              \
                        (thp)->schedinfo.ss_info,                           \
                        &((thp)->schedinfo.ss_info->replenishment),         \
                        1);                                                 \
    }

/* ---------------------------------------------------------------- */
/* External-scheduler identification                                */
/* Assigned to externs.h: scheduler_type                            */
/* ---------------------------------------------------------------- */

#define SCHEDULER_TYPE_DEFAULT  0

/* ---------------------------------------------------------------- */
/* APS critical-event propagation                                   */
/*                                                                  */
/* QRV doesn't implement the APS scheduler, but these flags are     */
/* still read/written across ker_fastmsg, ker_message, nano_event,  */
/* nano_pulse, ker_interrupt, nano_thread and kerext_page to carry  */
/* the "this event originated in an IO interrupt" marker used by    */
/* the SIGEV_FLAG_CRITICAL mechanism.  Keep the macros; revisit as  */
/* part of a future APS-removal sweep.                              */
/* ---------------------------------------------------------------- */

/* Values for thread_entry.sched_flags */

/* Is our thread critical now? */
#define AP_SCHED_RUNNING_CRIT   0x00000001
/* Thread always runs critical — AP_SCHED_RUNNING_CRIT is never cleared. */
#define AP_SCHED_PERM_CRIT      0x00000002
/* Not all critical time is billed as critical.  Set = bill to crit budget. */
#define AP_SCHED_BILL_AS_CRIT   0x00000004

#define AP_CLEAR_CRIT(thp) (                                                \
        (thp)->sched_flags &= ~(uint32_t)AP_SCHED_BILL_AS_CRIT,              \
        (thp)->sched_flags &= ((thp)->sched_flags & AP_SCHED_PERM_CRIT)      \
                ? ~0u                                                        \
                : ~(uint32_t)AP_SCHED_RUNNING_CRIT                           \
    )

#define AP_INHERIT_CRIT(to_thp, from_thp)                                   \
    ((to_thp)->sched_flags =                                                \
        (~(uint32_t)(AP_SCHED_RUNNING_CRIT | AP_SCHED_BILL_AS_CRIT) &       \
            (to_thp)->sched_flags) |                                        \
        ((from_thp)->sched_flags &                                          \
            (AP_SCHED_RUNNING_CRIT | AP_SCHED_BILL_AS_CRIT)))

#define AP_MARK_THREAD_CRITICAL(thp)                                        \
    ((thp)->sched_flags |= AP_SCHED_RUNNING_CRIT)

/*
 * Allow intrevent_add() to determine whether it's being called from an
 * IO interrupt.  (If intrevent_add is called from IO, it will set the
 * SIGEV_FLAG_CRITICAL bit to make the final receiving thread run
 * critical.)  Use AP_INTREVENT_FROM_IO(thp) to pass the thp parameter.
 * Example:
 *     intrevent_add(evp, AP_INTREVENT_FROM_IO(thp), 1);
 */
#define AP_INTREVENT_FROM_IO_FLAG   1
#define AP_INTREVENT_FROM_IO(thp)                                           \
    ((tThread *)((uintptr_t)(thp) | AP_INTREVENT_FROM_IO_FLAG))

/* ---------------------------------------------------------------- */
/* Pulse-delivery / thread-create flags                             */
/* ---------------------------------------------------------------- */

/* Flag options for nano_pulse.c::pulse_deliver() */
#define PULSE_DELIVER_APS_CRITICAL_FLAG     0x00000001

/* Flag options for nano_thread.c::thread_create() */
#define THREAD_CREATE_BLOCK_FLAG            0x00000001
#define THREAD_CREATE_APS_CRITICAL_FLAG     0x00000002

/* ---------------------------------------------------------------- */
/* Inline time snapshot                                             */
/* ---------------------------------------------------------------- */

#define SNAP_TIME_INLINE(tsp, incl_tod)                                     \
    {                                                                       \
        int64_t adjust;                                                     \
        extern volatile uint64_t *nssptr;                                   \
        do {                                                                \
            (tsp) = qtimeptr->nsec;                                         \
            if ((tsp) == -1) {                                              \
                snap_time_wakeup();                                         \
            }                                                               \
            adjust = (int64_t)qtimeptr->nsec_tod_adjust;                    \
            /* Try again if the time has changed under our feet. */         \
        } while ((tsp) != *nssptr);                                         \
        if ((incl_tod)) {                                                   \
            (tsp) += (uint64_t)adjust;                                      \
        }                                                                   \
    }

/* ---------------------------------------------------------------- */
/* CPU-specific overrides for intr_slock manipulation               */
/* ---------------------------------------------------------------- */

#ifndef CPU_SLOCK_INTR_LOCK
#define CPU_SLOCK_INTR_LOCK(l)      INTR_LOCK(l)
#endif
#ifndef CPU_SLOCK_INTR_UNLOCK
#define CPU_SLOCK_INTR_UNLOCK(l)    INTR_UNLOCK(l)
#endif
#ifndef CPU_SLOCK_LOCK
#define CPU_SLOCK_LOCK(l)           SPINLOCK(l)
#endif
#ifndef CPU_SLOCK_UNLOCK
#define CPU_SLOCK_UNLOCK(l)         SPINUNLOCK(l)
#endif

/* ---------------------------------------------------------------- */
/* Pril list manipulation (unordered)                               */
/*                                                                  */
/* TODO: figure out a better way of handling these later.           */
/* ---------------------------------------------------------------- */

#define LINKPRIL_REM(_object)                                               \
    LINK2_REM((LINK3_NODE *)(_object))

#define LINKPRIL_BEG(_queue, _object, _type)                                \
    LINK2_BEG(*(LINK3_NODE **)&(_queue), (LINK3_NODE *)(_object), _type)
