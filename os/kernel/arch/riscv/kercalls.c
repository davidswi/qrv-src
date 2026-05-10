/*
 * kercalls.c — Kernel-space syscall implementations
 *
 * When taskman.qkx (or any .qkx module) runs in S-mode, it cannot use
 * ecall to reach the kernel — ecall from S-mode traps to M-mode (OpenSBI),
 * not back to the kernel's syscall handler.
 *
 * These strong-symbol implementations call through ker_call_table[]
 * directly. They override the weak ecall-based stubs in libc when
 * kerlink resolves taskman.qkx symbols.
 *
 * License: Apache 2.0
 */

/*
 * Suppress typed syscall prototypes from qrv_core.h — we use generic
 * void* signatures here because arguments are passed through the
 * kerargs union as raw uint64_t slots.
 */
#define _QRV_NO_SYSCALL_PROTOS
#include "externs.h"
#include "ksymtab.h"

/*
 * __kercall_entry — assembly entry point that saves ALL caller registers
 * to the per-CPU kernel stack, then tail-calls __kercall_dispatch with
 * (num, frame_pointer).  Defined in arch/riscv/context_switch.S.
 *
 * Does NOT write to actives[cpu]->reg — that's done by __kercall_dispatch
 * after acquiring the kernel lock, preventing an SMP race where another
 * CPU's mark_running changes actives[this_cpu] between the read and the
 * register save.
 *
 * "Returns" when __ker_exit reschedules this thread via __ker_restore/sret.
 * At that point, a0 = REGSTATUS (return value from the kernel handler).
 */
extern long __kercall_entry(unsigned num, long a0, long a1, long a2,
                            long a3, long a4, long a5);
extern void __attribute__((noreturn)) __ker_restore(CPU_REGISTERS *regs);

/*
 * __kercall_dispatch — C dispatch function called from __kercall_entry.
 *
 * At this point the caller's full register context has been saved into
 * actives[cpu]->reg by the assembly entry, and we are on the per-CPU
 * kernel stack.  This function acquires the kernel, dispatches through
 * ker_call_table[], sets the return value via SETKSTATUS, and falls
 * through to __ker_exit (which never returns here).
 */
void __attribute__((noreturn))
__kercall_dispatch(unsigned num, CPU_REGISTERS *saved_frame)
{
    tThread *act;
    union kerargs kargs;
    int ret;

    /* Extract arguments from the saved frame (a0..a5 at entry time).
     * a0 was the syscall number, a1..a5 are the arguments. */
    memset(&kargs, 0, sizeof(kargs));
    uint64_t *kap = (uint64_t *)&kargs;
    kap[0] = saved_frame->gpr[RISCV_REG_A1];
    kap[1] = saved_frame->gpr[RISCV_REG_A2];
    kap[2] = saved_frame->gpr[RISCV_REG_A3];
    kap[3] = saved_frame->gpr[RISCV_REG_A4];
    kap[4] = saved_frame->gpr[RISCV_REG_A5];
    kap[5] = saved_frame->gpr[RISCV_REG_A6];

    acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
    act = get_active_thread_chk(get_cpunum());

    if (!act || !act->process)
        crash_halt("bad actives[] in __kercall_dispatch");

    /* Copy saved registers to act->reg under the kernel lock.
     * This is safe: actives[cpu] can't change while we hold the lock.
     * Preserve SPP from the thread's existing sstatus (user threads
     * have SPP=0, kernel threads have SPP=1). */
    {
        uint64_t old_spp = act->reg.sstatus & 0x100;  /* preserve SPP */
        act->reg = *saved_frame;
        act->reg.sstatus = (saved_frame->sstatus & ~0x100UL) | old_spp;
    }

    act->syscall = (int32_t)num;
    /* Clear a0 so REGSTATUS() returns 0 unless the handler sets it via SETKSTATUS */
    SETREGSTATUS(&act->reg, 0);
    /* Set a7 so KTYPE(act) returns the correct syscall number */
    REGTYPE(&act->reg) = num;

    /*
     * Clear the "saw error" and "buffered message" flags from the prior
     * kercall.  These are per-call state that must not leak across calls:
     * if QRV_FLG_THR_KERERR_SET persists, paths that test it
     * (e.g. ker_sync_condvar_wait's check after sync_mutex_unlock) will
     * abort silently and the thread won't block as intended.
     *
     * Mirrors openqnx MIPS kernel.S entry code which clears
     * _NTO_TF_KERERR_SET|_NTO_TF_BUFF_MSG on every syscall dispatch.
     */
    act->flags &= ~(QRV_FLG_THR_KERERR_SET | QRV_FLG_THR_BUFF_MSG);

#ifdef CONFIG_TRACE_SYSCALLS
    if (num != __KER_DBGPRINT
#ifndef CONFIG_TRACE_KERCALLS_SUPER_VERBOSE
        && num != __KER_SYNC_SEM_WAIT
        && num != __KER_MSG_INFO
#endif
        )
        DBGOUT("kercall: cpu=%u tid=%d num=%u\n", get_cpunum(), act->tid, num);
#endif

    /* Ring0 tripwire: bad func pointer → jalr to low address → crash.
     * Catches the corrupt-arg bug at dispatch time instead of later. */
    if (num == __KER_RING0) {
        uintptr_t func = (uintptr_t)kap[0];
        if (func < 0xffffffc000000000UL) {
            kprintf("RING0 TRIPWIRE: num=%u frame.a0=%lx a1=%lx a2=%lx "
                    "ra=%lx pc=%lx pid=%d tid=%d\n",
                    num,
                    (unsigned long)saved_frame->gpr[RISCV_REG_A0],
                    (unsigned long)saved_frame->gpr[RISCV_REG_A1],
                    (unsigned long)saved_frame->gpr[RISCV_REG_A2],
                    (unsigned long)saved_frame->gpr[RISCV_REG_RA],
                    (unsigned long)saved_frame->pc,
                    act->process ? act->process->pid : -1, act->tid);
            crash();
        }
    }
    ret = ker_call_table[num](act, &kargs);

#ifdef CONFIG_TRACE_SYSCALLS
    if (num != __KER_DBGPRINT
#ifndef CONFIG_TRACE_KERCALLS_SUPER_VERBOSE
        && num != __KER_SYNC_SEM_WAIT
        && num != __KER_MSG_INFO
#endif
        )
        DBGOUT("kercall: cpu=%u tid=%d num=%u ret=%d state=%u\n",
               get_cpunum(), act->tid, num, ret, act->state);
#endif

    /*
     * Set the return value in act->reg.gpr[a0] so that when
     * __ker_restore dispatches this thread, it resumes with
     * the correct return value in register a0.
     */
    if (ret == ENOERROR) {
        /* Handler already set the value via SETKSTATUS if needed.
         * REGSTATUS was cleared to 0 above, so if no SETKSTATUS
         * was called, the thread resumes with a0=0 (success). */
    } else {
        SETREGSTATUS(&act->reg, (uintptr_t)(-(long)ret));
    }

    /*
     * Fast path: if nothing changed (same thread still active, not
     * blocked, no SPECRET flags, no queued interrupt events), skip
     * __ker_exit and go directly to __ker_restore.  This avoids the
     * resched/intrevent_drain processing that can disturb dispatch
     * queue state for trivial kernel calls.
     *
     * __ker_exit is needed when the handler blocked the thread,
     * changed actives[], set SPECRET flags, or (crucially) an
     * interrupt handler queued a SIGEV_INTR / SIGEV_UNBLOCK event
     * that must be delivered to its target thread via drain.
     */
    {
        unsigned cpu = get_cpunum();
        if (act->state == STATE_RUNNING &&
            get_active_thread(cpu) == act &&
            !(act->flags & QRV_FLG_THR_SPECRET_MASK) &&
            !intrevent_pending) {
            if (act->reg.pc == 0) {
                kprintf("ZERO PC fast: tid%d pid%d num=%u ret=%d\n",
                        act->tid, act->process ? act->process->pid : -1,
                        num, ret);
                crash();
            }
            release_kernel();
            __ker_restore(&act->reg);
        }
    }

    /* Slow path: reschedule needed */
    __ker_exit();
}

/*
 * __kercall — ring0 kernel call from S-mode (taskman).
 *
 * Calls __kercall_entry (assembly) which saves ALL registers into
 * actives[cpu]->reg, dispatches, and goes through __ker_exit.
 * "Returns" via sret when the thread is rescheduled.
 *
 * Returns: value from a0 register (set by SETKSTATUS in the handler,
 *          or negative errno).
 */
static inline long __kercall(unsigned num, long a0, long a1, long a2,
                             long a3, long a4, long a5)
{
    return __kercall_entry(num, a0, a1, a2, a3, a4, a5);
}

/* Errno helper — same as libc's __sc_err */
static inline int __kc_err(long ret)
{
    if (ret < 0) {
        errno = (int)(-ret);
        return -1;
    }
    return (int)ret;
}

#define K(x) ((long)(x))

/* ================================================================
 * __KER_DBGPRINT — print a string from user/kernel space via kprintf.
 * Slot 3 (was __KER_SPARE1). Callable from anywhere, including libc.
 * ================================================================ */
int kdecl ker_dbgprint(tThread *act, struct kerargs_dbgprint *kap)
{
    const char *str = kap->str;
    size_t len = kap->len;
    char buf[256];

    if (str == NULL || len == 0)
        return 0;
    if (len > sizeof(buf))
        len = sizeof(buf);

    /* Copy from user/kernel space into a local buffer, stopping at NUL */
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        char c = str[i];
        if (c == '\0')
            break;
        buf[n++] = c;
    }

    /* Output atomically via kprintf's lock + prefix */
    if (n > 0)
        kprintf_raw(buf, n);

    return 0;
}

/* ================================================================
 * System
 * ================================================================ */

int Nop_r(void)
{
    return (int)__kercall(__KER_NOP, 0, 0, 0, 0, 0, 0);
}

int TraceEvent_r(unsigned *data)
{
    return (int)__kercall(__KER_TRACE_EVENT, K(data), 0, 0, 0, 0, 0);
}

void dbgprint(const char *str, size_t len)
{
    __kercall(__KER_DBGPRINT, K(str), K(len), 0, 0, 0, 0);
}

/*
 * __Ring0 — execute a function inside the kernel's critical section.
 *
 * Bypasses ker_call_table entirely: just sets INKERNEL flags, calls
 * the function directly, and returns the thread's KSTATUS.
 *
 * On 64-bit, the kerargs union doesn't carry arg for __KER_RING0
 * (confirmed by QNX 8 trace definitions), so we must NOT go through
 * ker_ring0().  Instead, call func(arg) directly.
 */
/*
 * __Ring0_r — execute func(arg) with the kernel lock held.
 *
 * Routed through __kercall_entry → ker_ring0 (slot 2) so that
 * the caller's full register context is saved BEFORE func(arg)
 * can change actives[].  This prevents func(arg) from corrupting
 * a newly-created thread's reg.pc via block_and_ready.
 */
long __Ring0_r(void (*func)(void *), void *arg)
{
    return __kercall(__KER_RING0, (long)func, (long)arg, 0, 0, 0, 0);
}

long __Ring0(void (*func)(void *), void *arg)
{
    return __Ring0_r(func, arg);
}

long SysCpupageGet_r(int index)
{
    return __kercall(__KER_SYS_CPUPAGE_GET, K(index), 0, 0, 0, 0, 0);
}

int SysCpupageSet_r(int index, long value)
{
    return (int)__kercall(__KER_SYS_CPUPAGE_SET, K(index), value, 0, 0, 0, 0);
}

/* ================================================================
 * Messages
 * ================================================================ */

int MsgCurrent_r(int rcvid)
{
    return (int)__kercall(__KER_MSG_CURRENT, K(rcvid), 0, 0, 0, 0, 0);
}

int MsgCurrent(int rcvid)
{
    return __kc_err(__kercall(__KER_MSG_CURRENT, K(rcvid), 0, 0, 0, 0, 0));
}

int MsgSendv_r(int coid, const void *siov, int sparts,
               const void *riov, int rparts)
{
    return (int)__kercall(__KER_MSG_SENDV,
        K(coid), K(siov), K(sparts), K(riov), K(rparts), 0);
}

int MsgSendv(int coid, const void *siov, int sparts,
             const void *riov, int rparts)
{
    return __kc_err(__kercall(__KER_MSG_SENDV,
        K(coid), K(siov), K(sparts), K(riov), K(rparts), 0));
}

int MsgSendvnc_r(int coid, const void *siov, int sparts,
                 const void *riov, int rparts)
{
    return (int)__kercall(__KER_MSG_SENDVNC,
        K(coid), K(siov), K(sparts), K(riov), K(rparts), 0);
}

int MsgSendvnc(int coid, const void *siov, int sparts,
               const void *riov, int rparts)
{
    return __kc_err(__kercall(__KER_MSG_SENDVNC,
        K(coid), K(siov), K(sparts), K(riov), K(rparts), 0));
}

int MsgSend_r(int coid, const void *smsg, int sbytes,
              void *rmsg, int rbytes)
{
    return (int)__kercall(__KER_MSG_SENDV,
        K(coid), K(smsg), K(-sbytes), K(rmsg), K(-rbytes), 0);
}

int MsgSend(int coid, const void *smsg, int sbytes,
            void *rmsg, int rbytes)
{
    return __kc_err(__kercall(__KER_MSG_SENDV,
        K(coid), K(smsg), K(-sbytes), K(rmsg), K(-rbytes), 0));
}

int MsgSendnc_r(int coid, const void *smsg, int sbytes,
                void *rmsg, int rbytes)
{
    return (int)__kercall(__KER_MSG_SENDVNC,
        K(coid), K(smsg), K(-sbytes), K(rmsg), K(-rbytes), 0);
}

int MsgSendnc(int coid, const void *smsg, int sbytes,
              void *rmsg, int rbytes)
{
    return __kc_err(__kercall(__KER_MSG_SENDVNC,
        K(coid), K(smsg), K(-sbytes), K(rmsg), K(-rbytes), 0));
}

int MsgError_r(int rcvid, int err)
{
    return (int)__kercall(__KER_MSG_ERROR, K(rcvid), K(err), 0, 0, 0, 0);
}

int MsgError(int rcvid, int err)
{
    return __kc_err(__kercall(__KER_MSG_ERROR, K(rcvid), K(err), 0, 0, 0, 0));
}

int MsgReceivev_r(int chid, const void *iov, int parts, void *info)
{
    return (int)__kercall(__KER_MSG_RECEIVEV,
        K(chid), K(iov), K(parts), K(info), 0, 0);
}

int MsgReceivev(int chid, const void *iov, int parts, void *info)
{
    return __kc_err(__kercall(__KER_MSG_RECEIVEV,
        K(chid), K(iov), K(parts), K(info), 0, 0));
}

int MsgReceive_r(int chid, void *msg, int bytes, void *info)
{
    return (int)__kercall(__KER_MSG_RECEIVEV,
        K(chid), K(msg), K(-bytes), K(info), 0, 0);
}

int MsgReceive(int chid, void *msg, int bytes, void *info)
{
    return __kc_err(__kercall(__KER_MSG_RECEIVEV,
        K(chid), K(msg), K(-bytes), K(info), 0, 0));
}

int MsgReplyv_r(int rcvid, int status, const void *iov, int parts)
{
    return (int)__kercall(__KER_MSG_REPLYV,
        K(rcvid), K(status), K(iov), K(parts), 0, 0);
}

int MsgReplyv(int rcvid, int status, const void *iov, int parts)
{
    return __kc_err(__kercall(__KER_MSG_REPLYV,
        K(rcvid), K(status), K(iov), K(parts), 0, 0));
}

int MsgReply_r(int rcvid, int status, const void *msg, int bytes)
{
    return (int)__kercall(__KER_MSG_REPLYV,
        K(rcvid), K(status), K(msg), K(-bytes), 0, 0);
}

int MsgReply(int rcvid, int status, const void *msg, int bytes)
{
    return __kc_err(__kercall(__KER_MSG_REPLYV,
        K(rcvid), K(status), K(msg), K(-bytes), 0, 0));
}

int MsgReadv_r(int rcvid, const void *iov, int parts, int offset)
{
    return (int)__kercall(__KER_MSG_READV,
        K(rcvid), K(iov), K(parts), K(offset), 0, 0);
}

int MsgReadv(int rcvid, const void *iov, int parts, int offset)
{
    return __kc_err(__kercall(__KER_MSG_READV,
        K(rcvid), K(iov), K(parts), K(offset), 0, 0));
}

int MsgRead_r(int rcvid, void *msg, int bytes, int offset)
{
    return (int)__kercall(__KER_MSG_READV,
        K(rcvid), K(msg), K(-bytes), K(offset), 0, 0);
}

int MsgRead(int rcvid, void *msg, int bytes, int offset)
{
    return __kc_err(__kercall(__KER_MSG_READV,
        K(rcvid), K(msg), K(-bytes), K(offset), 0, 0));
}

int MsgWritev_r(int rcvid, const void *iov, int parts, int offset)
{
    return (int)__kercall(__KER_MSG_WRITEV,
        K(rcvid), K(iov), K(parts), K(offset), 0, 0);
}

int MsgWritev(int rcvid, const void *iov, int parts, int offset)
{
    return __kc_err(__kercall(__KER_MSG_WRITEV,
        K(rcvid), K(iov), K(parts), K(offset), 0, 0));
}

int MsgWrite_r(int rcvid, const void *msg, int bytes, int offset)
{
    return (int)__kercall(__KER_MSG_WRITEV,
        K(rcvid), K(msg), K(-bytes), K(offset), 0, 0);
}

int MsgWrite(int rcvid, const void *msg, int bytes, int offset)
{
    return __kc_err(__kercall(__KER_MSG_WRITEV,
        K(rcvid), K(msg), K(-bytes), K(offset), 0, 0));
}

int MsgReadWritev_r(int src_rcvid, const void *src_iov, int src_parts,
                    int src_offset, int dst_rcvid, const void *dst_iov)
{
    return (int)__kercall(__KER_MSG_READWRITEV,
        K(src_rcvid), K(src_iov), K(src_parts),
        K(src_offset), K(dst_rcvid), K(dst_iov));
}

int MsgInfo_r(int rcvid, void *info)
{
    return (int)__kercall(__KER_MSG_INFO, K(rcvid), K(info), 0, 0, 0, 0);
}

int MsgInfo(int rcvid, void *info)
{
    return __kc_err(__kercall(__KER_MSG_INFO, K(rcvid), K(info), 0, 0, 0, 0));
}

int MsgSendPulse_r(int coid, int priority, int code, int value)
{
    return (int)__kercall(__KER_MSG_SEND_PULSE,
        K(coid), K(priority), K(code), K(value), 0, 0);
}

int MsgSendPulse(int coid, int priority, int code, int value)
{
    return __kc_err(__kercall(__KER_MSG_SEND_PULSE,
        K(coid), K(priority), K(code), K(value), 0, 0));
}

int MsgDeliverEvent_r(int rcvid, const void *event)
{
    return (int)__kercall(__KER_MSG_DELIVER_EVENT,
        K(rcvid), K(event), 0, 0, 0, 0);
}

int MsgDeliverEvent(int rcvid, const void *event)
{
    return __kc_err(__kercall(__KER_MSG_DELIVER_EVENT,
        K(rcvid), K(event), 0, 0, 0, 0));
}

int MsgKeyData_r(int rcvid, int op, unsigned key, unsigned *newkey,
                 const void *iov, int parts)
{
    return (int)__kercall(__KER_MSG_KEYDATA,
        K(rcvid), K(op), K(key), K(newkey), K(iov), K(parts));
}

int MsgKeyData(int rcvid, int op, unsigned key, unsigned *newkey,
               const void *iov, int parts)
{
    return __kc_err(__kercall(__KER_MSG_KEYDATA,
        K(rcvid), K(op), K(key), K(newkey), K(iov), K(parts)));
}

int MsgReadiov_r(int rcvid, const void *iov, int parts,
                 int offset, int flags)
{
    return (int)__kercall(__KER_MSG_READIOV,
        K(rcvid), K(iov), K(parts), K(offset), K(flags), 0);
}

int MsgReadiov(int rcvid, const void *iov, int parts,
               int offset, int flags)
{
    return __kc_err(__kercall(__KER_MSG_READIOV,
        K(rcvid), K(iov), K(parts), K(offset), K(flags), 0));
}

int MsgReceivePulsev_r(int chid, const void *iov, int parts, void *info)
{
    return (int)__kercall(__KER_MSG_RECEIVEPULSEV,
        K(chid), K(iov), K(parts), K(info), 0, 0);
}

int MsgReceivePulsev(int chid, const void *iov, int parts, void *info)
{
    return __kc_err(__kercall(__KER_MSG_RECEIVEPULSEV,
        K(chid), K(iov), K(parts), K(info), 0, 0));
}

int MsgReceivePulse_r(int chid, void *pulse, int bytes, void *info)
{
    return (int)__kercall(__KER_MSG_RECEIVEPULSEV,
        K(chid), K(pulse), K(-bytes), K(info), 0, 0);
}

int MsgReceivePulse(int chid, void *pulse, int bytes, void *info)
{
    return __kc_err(__kercall(__KER_MSG_RECEIVEPULSEV,
        K(chid), K(pulse), K(-bytes), K(info), 0, 0));
}

int MsgVerifyEvent_r(int rcvid, const void *event)
{
    return (int)__kercall(__KER_MSG_VERIFY_EVENT,
        K(rcvid), K(event), 0, 0, 0, 0);
}

int MsgVerifyEvent(int rcvid, const void *event)
{
    return __kc_err(__kercall(__KER_MSG_VERIFY_EVENT,
        K(rcvid), K(event), 0, 0, 0, 0));
}

/* ================================================================
 * Channels & Connections
 * ================================================================ */

int ChannelCreate_r(unsigned flags)
{
    return (int)__kercall(__KER_CHANNEL_CREATE, K(flags), 0, 0, 0, 0, 0);
}

int ChannelCreate(unsigned flags)
{
    return __kc_err(__kercall(__KER_CHANNEL_CREATE, K(flags), 0, 0, 0, 0, 0));
}

int ChannelDestroy_r(int chid)
{
    return (int)__kercall(__KER_CHANNEL_DESTROY, K(chid), 0, 0, 0, 0, 0);
}

int ChannelDestroy(int chid)
{
    return __kc_err(__kercall(__KER_CHANNEL_DESTROY, K(chid), 0, 0, 0, 0, 0));
}

int ChannelConnectAttr_r(unsigned id, void *old_attr,
                         void *new_attr, unsigned flags)
{
    return (int)__kercall(__KER_CHANCON_ATTR,
        K(id), K(old_attr), K(new_attr), K(flags), 0, 0);
}

int ChannelConnectAttr(unsigned id, void *old_attr,
                       void *new_attr, unsigned flags)
{
    return __kc_err(__kercall(__KER_CHANCON_ATTR,
        K(id), K(old_attr), K(new_attr), K(flags), 0, 0));
}

int ConnectAttach_r(unsigned nd, int pid, int chid,
                    unsigned index, int flags)
{
    return (int)__kercall(__KER_CONNECT_ATTACH,
        K(nd), K(pid), K(chid), K(index), K(flags), 0);
}

int ConnectAttach(unsigned nd, int pid, int chid,
                  unsigned index, int flags)
{
    return __kc_err(__kercall(__KER_CONNECT_ATTACH,
        K(nd), K(pid), K(chid), K(index), K(flags), 0));
}

int ConnectDetach_r(int coid)
{
    return (int)__kercall(__KER_CONNECT_DETACH, K(coid), 0, 0, 0, 0, 0);
}

int ConnectDetach(int coid)
{
    return __kc_err(__kercall(__KER_CONNECT_DETACH, K(coid), 0, 0, 0, 0, 0));
}

int ConnectServerInfo_r(int pid, int coid, void *info)
{
    return (int)__kercall(__KER_CONNECT_SERVER_INFO,
        K(pid), K(coid), K(info), 0, 0, 0);
}

int ConnectServerInfo(int pid, int coid, void *info)
{
    return __kc_err(__kercall(__KER_CONNECT_SERVER_INFO,
        K(pid), K(coid), K(info), 0, 0, 0));
}

int ConnectClientInfo_r(int scoid, void *info, int ngroups)
{
    return (int)__kercall(__KER_CONNECT_CLIENT_INFO,
        K(scoid), K(info), K(ngroups), 0, 0, 0);
}

int ConnectClientInfo(int scoid, void *info, int ngroups)
{
    return __kc_err(__kercall(__KER_CONNECT_CLIENT_INFO,
        K(scoid), K(info), K(ngroups), 0, 0, 0));
}

int ConnectFlags_r(int pid, int coid, unsigned mask, unsigned bits)
{
    return (int)__kercall(__KER_CONNECT_FLAGS,
        K(pid), K(coid), K(mask), K(bits), 0, 0);
}

int ConnectFlags(int pid, int coid, unsigned mask, unsigned bits)
{
    return __kc_err(__kercall(__KER_CONNECT_FLAGS,
        K(pid), K(coid), K(mask), K(bits), 0, 0));
}

/* ================================================================
 * Threads
 * ================================================================ */

int ThreadCreate_r(int pid, void *func, void *arg, void *attr)
{
    return (int)__kercall(__KER_THREAD_CREATE,
        K(pid), K(func), K(arg), K(attr), 0, 0);
}

int ThreadCreate(int pid, void *func, void *arg, void *attr)
{
    return __kc_err(__kercall(__KER_THREAD_CREATE,
        K(pid), K(func), K(arg), K(attr), 0, 0));
}

int ThreadDestroy_r(int tid, int priority, void *status)
{
    return (int)__kercall(__KER_THREAD_DESTROY,
        K(tid), K(priority), K(status), 0, 0, 0);
}

int ThreadDestroy(int tid, int priority, void *status)
{
    return __kc_err(__kercall(__KER_THREAD_DESTROY,
        K(tid), K(priority), K(status), 0, 0, 0));
}

int ThreadDestroyAll_r(void)
{
    return (int)__kercall(__KER_THREAD_DESTROYALL, 0, 0, 0, 0, 0, 0);
}

int ThreadDetach_r(int tid)
{
    return (int)__kercall(__KER_THREAD_DETACH, K(tid), 0, 0, 0, 0, 0);
}

int ThreadDetach(int tid)
{
    return __kc_err(__kercall(__KER_THREAD_DETACH, K(tid), 0, 0, 0, 0, 0));
}

int ThreadJoin_r(int tid, void **status)
{
    return (int)__kercall(__KER_THREAD_JOIN, K(tid), K(status), 0, 0, 0, 0);
}

int ThreadJoin(int tid, void **status)
{
    return __kc_err(__kercall(__KER_THREAD_JOIN, K(tid), K(status), 0, 0, 0, 0));
}

int ThreadCancel_r(int tid, void (*canstub)(void))
{
    return (int)__kercall(__KER_THREAD_CANCEL,
        K(tid), K(canstub), 0, 0, 0, 0);
}

int ThreadCancel(int tid, void (*canstub)(void))
{
    return __kc_err(__kercall(__KER_THREAD_CANCEL,
        K(tid), K(canstub), 0, 0, 0, 0));
}

int ThreadCtl_r(int cmd, void *data)
{
    return (int)__kercall(__KER_THREAD_CTL, K(cmd), K(data), 0, 0, 0, 0);
}

int ThreadCtl(int cmd, void *data)
{
    return __kc_err(__kercall(__KER_THREAD_CTL, K(cmd), K(data), 0, 0, 0, 0));
}

/* ================================================================
 * Interrupts
 * ================================================================ */

int InterruptAttachThread_r(int intr, unsigned flags)
{
    return (int)__kercall(__KER_INTERRUPT_ATTACH_THREAD,
        K(intr), K(flags), 0, 0, 0, 0);
}

int InterruptAttachThread(int intr, unsigned flags)
{
    kprintf("InterruptAttachThread(intr=%d flags=0x%x) caller=%p\n",
            intr, flags, __builtin_return_address(0));
    return __kc_err(__kercall(__KER_INTERRUPT_ATTACH_THREAD,
        K(intr), K(flags), 0, 0, 0, 0));
}

int InterruptDetach_r(int id)
{
    return (int)__kercall(__KER_INTERRUPT_DETACH, K(id), 0, 0, 0, 0, 0);
}

int InterruptDetach(int id)
{
    return __kc_err(__kercall(__KER_INTERRUPT_DETACH, K(id), 0, 0, 0, 0, 0));
}

int InterruptWait_r(int flags, const void *timeout)
{
    return (int)__kercall(__KER_INTERRUPT_WAIT,
        K(flags), K(timeout), 0, 0, 0, 0);
}

int InterruptWait(int flags, const void *timeout)
{
    return __kc_err(__kercall(__KER_INTERRUPT_WAIT,
        K(flags), K(timeout), 0, 0, 0, 0));
}

int InterruptMask_r(int intr, int id)
{
    return (int)__kercall(__KER_INTERRUPT_MASK,
        K(intr), K(id), 0, 0, 0, 0);
}

int InterruptUnmask_r(int intr, int id)
{
    return (int)__kercall(__KER_INTERRUPT_UNMASK,
        K(intr), K(id), 0, 0, 0, 0);
}

/* ================================================================
 * Clocks & Timers
 * ================================================================ */

int ClockTime_r(int id, const void *newtime, void *oldtime)
{
    return (int)__kercall(__KER_CLOCK_TIME,
        K(id), K(newtime), K(oldtime), 0, 0, 0);
}

int ClockTime(int id, const void *newtime, void *oldtime)
{
    return __kc_err(__kercall(__KER_CLOCK_TIME,
        K(id), K(newtime), K(oldtime), 0, 0, 0));
}

int ClockAdjust_r(int id, const void *newadj, void *oldadj)
{
    return (int)__kercall(__KER_CLOCK_ADJUST,
        K(id), K(newadj), K(oldadj), 0, 0, 0);
}

int ClockAdjust(int id, const void *newadj, void *oldadj)
{
    return __kc_err(__kercall(__KER_CLOCK_ADJUST,
        K(id), K(newadj), K(oldadj), 0, 0, 0));
}

int ClockPeriod_r(int id, const void *newp, void *oldp, int reserved)
{
    return (int)__kercall(__KER_CLOCK_PERIOD,
        K(id), K(newp), K(oldp), K(reserved), 0, 0);
}

int ClockPeriod(int id, const void *newp, void *oldp, int reserved)
{
    return __kc_err(__kercall(__KER_CLOCK_PERIOD,
        K(id), K(newp), K(oldp), K(reserved), 0, 0));
}

int ClockId_r(int pid, int tid)
{
    return (int)__kercall(__KER_CLOCK_ID, K(pid), K(tid), 0, 0, 0, 0);
}

int ClockId(int pid, int tid)
{
    return __kc_err(__kercall(__KER_CLOCK_ID, K(pid), K(tid), 0, 0, 0, 0));
}

int TimerCreate_r(int clockid, const void *event)
{
    return (int)__kercall(__KER_TIMER_CREATE,
        K(clockid), K(event), 0, 0, 0, 0);
}

int TimerCreate(int clockid, const void *event)
{
    return __kc_err(__kercall(__KER_TIMER_CREATE,
        K(clockid), K(event), 0, 0, 0, 0));
}

int TimerDestroy_r(int id)
{
    return (int)__kercall(__KER_TIMER_DESTROY, K(id), 0, 0, 0, 0, 0);
}

int TimerDestroy(int id)
{
    return __kc_err(__kercall(__KER_TIMER_DESTROY, K(id), 0, 0, 0, 0, 0));
}

int TimerSettime_r(int id, int flags, const void *itime, void *oitime)
{
    return (int)__kercall(__KER_TIMER_SETTIME,
        K(id), K(flags), K(itime), K(oitime), 0, 0);
}

int TimerSettime(int id, int flags, const void *itime, void *oitime)
{
    return __kc_err(__kercall(__KER_TIMER_SETTIME,
        K(id), K(flags), K(itime), K(oitime), 0, 0));
}

int TimerInfo_r(int pid, int id, int flags, void *info)
{
    return (int)__kercall(__KER_TIMER_INFO,
        K(pid), K(id), K(flags), K(info), 0, 0);
}

int TimerInfo(int pid, int id, int flags, void *info)
{
    return __kc_err(__kercall(__KER_TIMER_INFO,
        K(pid), K(id), K(flags), K(info), 0, 0));
}

int TimerAlarm_r(int clockid, const void *itime, void *otime)
{
    return (int)__kercall(__KER_TIMER_ALARM,
        K(clockid), K(itime), K(otime), 0, 0, 0);
}

int TimerAlarm(int clockid, const void *itime, void *otime)
{
    return __kc_err(__kercall(__KER_TIMER_ALARM,
        K(clockid), K(itime), K(otime), 0, 0, 0));
}

int TimerTimeout_r(int clockid, int flags, const void *event,
                   const void *ntime, void *otime)
{
    return (int)__kercall(__KER_TIMER_TIMEOUT,
        K(clockid), K(flags), K(event), K(ntime), K(otime), 0);
}

int TimerTimeout(int clockid, int flags, const void *event,
                 const void *ntime, void *otime)
{
    return __kc_err(__kercall(__KER_TIMER_TIMEOUT,
        K(clockid), K(flags), K(event), K(ntime), K(otime), 0));
}

/* ================================================================
 * Synchronization
 * ================================================================ */

int SyncTypeCreate_r(unsigned type, void *sync, const void *attr)
{
    return (int)__kercall(__KER_SYNC_CREATE,
        K(type), K(sync), K(attr), 0, 0, 0);
}

int SyncTypeCreate(unsigned type, void *sync, const void *attr)
{
    return __kc_err(__kercall(__KER_SYNC_CREATE,
        K(type), K(sync), K(attr), 0, 0, 0));
}

int SyncDestroy_r(void *sync)
{
    return (int)__kercall(__KER_SYNC_DESTROY, K(sync), 0, 0, 0, 0, 0);
}

int SyncDestroy(void *sync)
{
    return __kc_err(__kercall(__KER_SYNC_DESTROY, K(sync), 0, 0, 0, 0, 0));
}

int SyncMutexLock_r(void *sync)
{
    return (int)__kercall(__KER_SYNC_MUTEX_LOCK, K(sync), 0, 0, 0, 0, 0);
}

int SyncMutexLock(void *sync)
{
    return __kc_err(__kercall(__KER_SYNC_MUTEX_LOCK, K(sync), 0, 0, 0, 0, 0));
}

int SyncMutexUnlock_r(void *sync)
{
    return (int)__kercall(__KER_SYNC_MUTEX_UNLOCK, K(sync), 0, 0, 0, 0, 0);
}

int SyncMutexUnlock(void *sync)
{
    return __kc_err(__kercall(__KER_SYNC_MUTEX_UNLOCK, K(sync), 0, 0, 0, 0, 0));
}

int SyncCondvarWait_r(void *sync, void *mutex)
{
    return (int)__kercall(__KER_SYNC_CONDVAR_WAIT,
        K(sync), K(mutex), 0, 0, 0, 0);
}

int SyncCondvarWait(void *sync, void *mutex)
{
    return __kc_err(__kercall(__KER_SYNC_CONDVAR_WAIT,
        K(sync), K(mutex), 0, 0, 0, 0));
}

int SyncCondvarSignal_r(void *sync, int all)
{
    return (int)__kercall(__KER_SYNC_CONDVAR_SIGNAL,
        K(sync), K(all), 0, 0, 0, 0);
}

int SyncCondvarSignal(void *sync, int all)
{
    return __kc_err(__kercall(__KER_SYNC_CONDVAR_SIGNAL,
        K(sync), K(all), 0, 0, 0, 0));
}

int SyncSemPost_r(void *sync)
{
    return (int)__kercall(__KER_SYNC_SEM_POST, K(sync), 0, 0, 0, 0, 0);
}

int SyncSemPost(void *sync)
{
    return __kc_err(__kercall(__KER_SYNC_SEM_POST, K(sync), 0, 0, 0, 0, 0));
}

int SyncSemWait_r(void *sync, int tryto)
{
    return (int)__kercall(__KER_SYNC_SEM_WAIT, K(sync), K(tryto), 0, 0, 0, 0);
}

int SyncSemWait(void *sync, int tryto)
{
    return __kc_err(__kercall(__KER_SYNC_SEM_WAIT,
        K(sync), K(tryto), 0, 0, 0, 0));
}

int SyncCtl_r(int cmd, void *sync, void *data)
{
    return (int)__kercall(__KER_SYNC_CTL,
        K(cmd), K(sync), K(data), 0, 0, 0);
}

int SyncCtl(int cmd, void *sync, void *data)
{
    return __kc_err(__kercall(__KER_SYNC_CTL,
        K(cmd), K(sync), K(data), 0, 0, 0));
}

int SyncMutexRevive_r(void *sync)
{
    return (int)__kercall(__KER_SYNC_MUTEX_REVIVE, K(sync), 0, 0, 0, 0, 0);
}

int SyncMutexRevive(void *sync)
{
    return __kc_err(__kercall(__KER_SYNC_MUTEX_REVIVE,
        K(sync), 0, 0, 0, 0, 0));
}

/* ================================================================
 * Scheduling
 * ================================================================ */

int SchedGet_r(int pid, int tid, void *param)
{
    return (int)__kercall(__KER_SCHED_GET,
        K(pid), K(tid), K(param), 0, 0, 0);
}

int SchedGet(int pid, int tid, void *param)
{
    return __kc_err(__kercall(__KER_SCHED_GET,
        K(pid), K(tid), K(param), 0, 0, 0));
}

int SchedSet_r(int pid, int tid, int algorithm, const void *param)
{
    return (int)__kercall(__KER_SCHED_SET,
        K(pid), K(tid), K(algorithm), K(param), 0, 0);
}

int SchedSet(int pid, int tid, int algorithm, const void *param)
{
    return __kc_err(__kercall(__KER_SCHED_SET,
        K(pid), K(tid), K(algorithm), K(param), 0, 0));
}

int SchedYield_r(void)
{
    return (int)__kercall(__KER_SCHED_YIELD, 0, 0, 0, 0, 0, 0);
}

int SchedYield(void)
{
    return __kc_err(__kercall(__KER_SCHED_YIELD, 0, 0, 0, 0, 0, 0));
}

int SchedInfo_r(int pid, int algorithm, void *info)
{
    return (int)__kercall(__KER_SCHED_INFO,
        K(pid), K(algorithm), K(info), 0, 0, 0);
}

int SchedInfo(int pid, int algorithm, void *info)
{
    return __kc_err(__kercall(__KER_SCHED_INFO,
        K(pid), K(algorithm), K(info), 0, 0, 0));
}

int SchedCtl_r(int cmd, void *data, size_t length)
{
    return (int)__kercall(__KER_SCHED_CTL,
        K(cmd), K(data), K(length), 0, 0, 0);
}

int SchedCtl(int cmd, void *data, size_t length)
{
    return __kc_err(__kercall(__KER_SCHED_CTL,
        K(cmd), K(data), K(length), 0, 0, 0));
}

/* ================================================================
 * Network (QNET internal)
 * ================================================================ */

int NetCred_r(int coid, const void *info)
{
    return (int)__kercall(__KER_NET_CRED, K(coid), K(info), 0, 0, 0, 0);
}

int NetCred(int coid, const void *info)
{
    return __kc_err(__kercall(__KER_NET_CRED, K(coid), K(info), 0, 0, 0, 0));
}

int NetVtid_r(int vtid, const void *info)
{
    return (int)__kercall(__KER_NET_VTID, K(vtid), K(info), 0, 0, 0, 0);
}

int NetVtid(int vtid, const void *info)
{
    return __kc_err(__kercall(__KER_NET_VTID, K(vtid), K(info), 0, 0, 0, 0));
}

int NetUnblock_r(int vtid)
{
    return (int)__kercall(__KER_NET_UNBLOCK, K(vtid), 0, 0, 0, 0, 0);
}

int NetUnblock(int vtid)
{
    return __kc_err(__kercall(__KER_NET_UNBLOCK, K(vtid), 0, 0, 0, 0, 0));
}

int NetInfoscoid_r(int local_scoid, int remote_scoid)
{
    return (int)__kercall(__KER_NET_INFOSCOID,
        K(local_scoid), K(remote_scoid), 0, 0, 0, 0);
}

int NetInfoscoid(int local_scoid, int remote_scoid)
{
    return __kc_err(__kercall(__KER_NET_INFOSCOID,
        K(local_scoid), K(remote_scoid), 0, 0, 0, 0));
}

int NetSignalKill_r(void *sigdata, void *cred)
{ (void)sigdata;(void)cred; return -ENOSYS; }

int NetSignalKill(void *sigdata, void *cred)
{ return __kc_err((long)NetSignalKill_r(sigdata, cred)); }

/* ================================================================
 * Misc
 * ================================================================ */


/* ================================================================
 * Export all symbols so kerlink can override weak libc stubs
 * ================================================================ */

EXPORT_SYMBOL(Nop_r);
EXPORT_SYMBOL(TraceEvent_r);
EXPORT_SYMBOL(dbgprint);
EXPORT_SYMBOL(__Ring0_r);
EXPORT_SYMBOL(__Ring0);
EXPORT_SYMBOL(SysCpupageGet_r);
EXPORT_SYMBOL(SysCpupageSet_r);

EXPORT_SYMBOL(MsgCurrent_r);
EXPORT_SYMBOL(MsgCurrent);
EXPORT_SYMBOL(MsgSendv_r);
EXPORT_SYMBOL(MsgSendv);
EXPORT_SYMBOL(MsgSendvnc_r);
EXPORT_SYMBOL(MsgSendvnc);
EXPORT_SYMBOL(MsgSend_r);
EXPORT_SYMBOL(MsgSend);
EXPORT_SYMBOL(MsgSendnc_r);
EXPORT_SYMBOL(MsgSendnc);
EXPORT_SYMBOL(MsgError_r);
EXPORT_SYMBOL(MsgError);
EXPORT_SYMBOL(MsgReceivev_r);
EXPORT_SYMBOL(MsgReceivev);
EXPORT_SYMBOL(MsgReceive_r);
EXPORT_SYMBOL(MsgReceive);
EXPORT_SYMBOL(MsgReplyv_r);
EXPORT_SYMBOL(MsgReplyv);
EXPORT_SYMBOL(MsgReply_r);
EXPORT_SYMBOL(MsgReply);
EXPORT_SYMBOL(MsgReadv_r);
EXPORT_SYMBOL(MsgReadv);
EXPORT_SYMBOL(MsgRead_r);
EXPORT_SYMBOL(MsgRead);
EXPORT_SYMBOL(MsgWritev_r);
EXPORT_SYMBOL(MsgWritev);
EXPORT_SYMBOL(MsgWrite_r);
EXPORT_SYMBOL(MsgWrite);
EXPORT_SYMBOL(MsgReadWritev_r);
EXPORT_SYMBOL(MsgInfo_r);
EXPORT_SYMBOL(MsgInfo);
EXPORT_SYMBOL(MsgSendPulse_r);
EXPORT_SYMBOL(MsgSendPulse);
EXPORT_SYMBOL(MsgDeliverEvent_r);
EXPORT_SYMBOL(MsgDeliverEvent);
EXPORT_SYMBOL(MsgKeyData_r);
EXPORT_SYMBOL(MsgKeyData);
EXPORT_SYMBOL(MsgReadiov_r);
EXPORT_SYMBOL(MsgReadiov);
EXPORT_SYMBOL(MsgReceivePulsev_r);
EXPORT_SYMBOL(MsgReceivePulsev);
EXPORT_SYMBOL(MsgReceivePulse_r);
EXPORT_SYMBOL(MsgReceivePulse);
EXPORT_SYMBOL(MsgVerifyEvent_r);
EXPORT_SYMBOL(MsgVerifyEvent);

EXPORT_SYMBOL(ChannelCreate_r);
EXPORT_SYMBOL(ChannelCreate);
EXPORT_SYMBOL(ChannelDestroy_r);
EXPORT_SYMBOL(ChannelDestroy);
EXPORT_SYMBOL(ChannelConnectAttr_r);
EXPORT_SYMBOL(ChannelConnectAttr);
EXPORT_SYMBOL(ConnectAttach_r);
EXPORT_SYMBOL(ConnectAttach);
EXPORT_SYMBOL(ConnectDetach_r);
EXPORT_SYMBOL(ConnectDetach);
EXPORT_SYMBOL(ConnectServerInfo_r);
EXPORT_SYMBOL(ConnectServerInfo);
EXPORT_SYMBOL(ConnectClientInfo_r);
EXPORT_SYMBOL(ConnectClientInfo);
EXPORT_SYMBOL(ConnectFlags_r);
EXPORT_SYMBOL(ConnectFlags);

EXPORT_SYMBOL(ThreadCreate_r);
EXPORT_SYMBOL(ThreadCreate);
EXPORT_SYMBOL(ThreadDestroy_r);
EXPORT_SYMBOL(ThreadDestroy);
EXPORT_SYMBOL(ThreadDestroyAll_r);
EXPORT_SYMBOL(ThreadDetach_r);
EXPORT_SYMBOL(ThreadDetach);
EXPORT_SYMBOL(ThreadJoin_r);
EXPORT_SYMBOL(ThreadJoin);
EXPORT_SYMBOL(ThreadCancel_r);
EXPORT_SYMBOL(ThreadCancel);
EXPORT_SYMBOL(ThreadCtl_r);
EXPORT_SYMBOL(ThreadCtl);

EXPORT_SYMBOL(InterruptAttachThread_r);
EXPORT_SYMBOL(InterruptAttachThread);
EXPORT_SYMBOL(InterruptDetach_r);
EXPORT_SYMBOL(InterruptDetach);
EXPORT_SYMBOL(InterruptWait_r);
EXPORT_SYMBOL(InterruptWait);
EXPORT_SYMBOL(InterruptMask_r);
EXPORT_SYMBOL(InterruptUnmask_r);

EXPORT_SYMBOL(ClockTime_r);
EXPORT_SYMBOL(ClockTime);
EXPORT_SYMBOL(ClockAdjust_r);
EXPORT_SYMBOL(ClockAdjust);
EXPORT_SYMBOL(ClockPeriod_r);
EXPORT_SYMBOL(ClockPeriod);
EXPORT_SYMBOL(ClockId_r);
EXPORT_SYMBOL(ClockId);
EXPORT_SYMBOL(TimerCreate_r);
EXPORT_SYMBOL(TimerCreate);
EXPORT_SYMBOL(TimerDestroy_r);
EXPORT_SYMBOL(TimerDestroy);
EXPORT_SYMBOL(TimerSettime_r);
EXPORT_SYMBOL(TimerSettime);
EXPORT_SYMBOL(TimerInfo_r);
EXPORT_SYMBOL(TimerInfo);
EXPORT_SYMBOL(TimerAlarm_r);
EXPORT_SYMBOL(TimerAlarm);
EXPORT_SYMBOL(TimerTimeout_r);
EXPORT_SYMBOL(TimerTimeout);

EXPORT_SYMBOL(SyncTypeCreate_r);
EXPORT_SYMBOL(SyncTypeCreate);
EXPORT_SYMBOL(SyncDestroy_r);
EXPORT_SYMBOL(SyncDestroy);
EXPORT_SYMBOL(SyncMutexLock_r);
EXPORT_SYMBOL(SyncMutexLock);
EXPORT_SYMBOL(SyncMutexUnlock_r);
EXPORT_SYMBOL(SyncMutexUnlock);
EXPORT_SYMBOL(SyncCondvarWait_r);
EXPORT_SYMBOL(SyncCondvarWait);
EXPORT_SYMBOL(SyncCondvarSignal_r);
EXPORT_SYMBOL(SyncCondvarSignal);
EXPORT_SYMBOL(SyncSemPost_r);
EXPORT_SYMBOL(SyncSemPost);
EXPORT_SYMBOL(SyncSemWait_r);
EXPORT_SYMBOL(SyncSemWait);
EXPORT_SYMBOL(SyncCtl_r);
EXPORT_SYMBOL(SyncCtl);
EXPORT_SYMBOL(SyncMutexRevive_r);
EXPORT_SYMBOL(SyncMutexRevive);

EXPORT_SYMBOL(SchedGet_r);
EXPORT_SYMBOL(SchedGet);
EXPORT_SYMBOL(SchedSet_r);
EXPORT_SYMBOL(SchedSet);
EXPORT_SYMBOL(SchedYield_r);
EXPORT_SYMBOL(SchedYield);
EXPORT_SYMBOL(SchedInfo_r);
EXPORT_SYMBOL(SchedInfo);
EXPORT_SYMBOL(SchedCtl_r);
EXPORT_SYMBOL(SchedCtl);

EXPORT_SYMBOL(NetCred_r);
EXPORT_SYMBOL(NetCred);
EXPORT_SYMBOL(NetVtid_r);
EXPORT_SYMBOL(NetVtid);
EXPORT_SYMBOL(NetUnblock_r);
EXPORT_SYMBOL(NetUnblock);
EXPORT_SYMBOL(NetInfoscoid_r);
EXPORT_SYMBOL(NetInfoscoid);
EXPORT_SYMBOL(NetSignalKill_r);
EXPORT_SYMBOL(NetSignalKill);

