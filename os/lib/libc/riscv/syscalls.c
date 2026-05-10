/*
 * QRV-OS libc — RISC-V syscall stubs
 *
 * Every non-spare __KER_* call gets:
 *   Foo_r()  — raw ecall, returns kernel value directly
 *   Foo()    — wraps _r, sets errno on negative, returns -1
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <sys/kercalls.h>
#include <sys/qrv_ident.h>
#include <sys/compiler.h>
#include <stddef.h>

/* .qrv section identification */
QRV_IDENT(QRV_TYPE_SHLIB, 0, 1);

/* ================================================================
 * RISC-V ecall wrappers (U-mode -> S-mode trap, scause=8)
 *
 *   a7      = syscall number (__KER_*)
 *   a0-a5   = arguments 1-6
 *   a0      = return value
 * ================================================================ */

ALWAYS_INLINE long __sc0(long n)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0");
    asm volatile ("ecall":"=r" (a0):"r"(a7):"memory");
    return a0;
}

ALWAYS_INLINE long __sc1(long n, long _a0)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    asm volatile ("ecall":"+r" (a0):"r"(a7):"memory");
    return a0;
}

ALWAYS_INLINE long __sc2(long n, long _a0, long _a1)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    register long a1 asm("a1") = _a1;
    asm volatile ("ecall":"+r" (a0):"r"(a1), "r"(a7):"memory");
    return a0;
}

ALWAYS_INLINE long __sc3(long n, long _a0, long _a1, long _a2)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    register long a1 asm("a1") = _a1;
    register long a2 asm("a2") = _a2;
    asm volatile ("ecall":"+r" (a0)
                  :"r"(a1), "r"(a2), "r"(a7):"memory");
    return a0;
}

ALWAYS_INLINE long __sc4(long n, long _a0, long _a1, long _a2, long _a3)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    register long a1 asm("a1") = _a1;
    register long a2 asm("a2") = _a2;
    register long a3 asm("a3") = _a3;
    asm volatile ("ecall":"+r" (a0)
                  :"r"(a1), "r"(a2), "r"(a3), "r"(a7):"memory");
    return a0;
}

ALWAYS_INLINE long __sc5(long n, long _a0, long _a1, long _a2, long _a3, long _a4)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    register long a1 asm("a1") = _a1;
    register long a2 asm("a2") = _a2;
    register long a3 asm("a3") = _a3;
    register long a4 asm("a4") = _a4;
    asm volatile ("ecall":"+r" (a0)
                  :"r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a7)
                  :"memory");
    return a0;
}

ALWAYS_INLINE long __sc6(long n, long _a0, long _a1, long _a2,
                         long _a3, long _a4, long _a5)
{
    register long a7 asm("a7") = n;
    register long a0 asm("a0") = _a0;
    register long a1 asm("a1") = _a1;
    register long a2 asm("a2") = _a2;
    register long a3 asm("a3") = _a3;
    register long a4 asm("a4") = _a4;
    register long a5 asm("a5") = _a5;
    asm volatile ("ecall":"+r" (a0)
                  :"r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a5), "r"(a7)
                  :"memory");
    return a0;
}

/* Errno helper */
static inline int __sc_err(long ret)
{
    if (ret < 0) {
        errno = (int) (-ret);
        return -1;
    }
    return (int) ret;
}

/* Shorthand: L casts to long */
#define L(x) ((long)(x))

/*
 * All syscall functions are weak so that kernel-space code (taskman.qkx)
 * can be overridden by strong symbols from the kernel's kercalls.c.
 * User-space programs get these ecall-based versions by default.
 */
#define WEAK __attribute__((weak))

/* ================================================================
 * System
 * ================================================================ */

/* 0: NOP */
WEAK int Nop_r(void)
{
    return (int) __sc0(__KER_NOP);
}

/* 1: TraceEvent */
WEAK int TraceEvent_r(unsigned *data)
{
    return (int) __sc1(__KER_TRACE_EVENT, L(data));
}

/* 2: Ring0 */
WEAK long __Ring0_r(void (*func)(void *), void *arg)
{
    return __sc2(__KER_RING0, L(func), L(arg));
}

WEAK long __Ring0(void (*func)(void *), void *arg)
{
    return __sc2(__KER_RING0, L(func), L(arg));
}

/* 7: SysCpupageGet */
WEAK long SysCpupageGet_r(int index)
{
    return __sc1(__KER_SYS_CPUPAGE_GET, L(index));
}

/* 8: SysCpupageSet */
WEAK int SysCpupageSet_r(int index, long value)
{
    return (int) __sc2(__KER_SYS_CPUPAGE_SET, L(index), value);
}

/* 3: dbgprint — print a string via the kernel console */
WEAK void dbgprint(const char *str, size_t len)
{
    __sc2(__KER_DBGPRINT, L(str), L(len));
}

/* ================================================================
 * Messages
 * ================================================================ */

/* 10: MsgCurrent */
WEAK int MsgCurrent_r(int rcvid)
{
    return (int) __sc1(__KER_MSG_CURRENT, L(rcvid));
}

WEAK int MsgCurrent(int rcvid)
{
    return __sc_err(__sc1(__KER_MSG_CURRENT, L(rcvid)));
}

/* 11: MsgSendv */
WEAK int MsgSendv_r(int coid, const void *siov, int sparts, const void *riov, int rparts)
{
    return (int) __sc5(__KER_MSG_SENDV, L(coid), L(siov), L(sparts), L(riov), L(rparts));
}

WEAK int MsgSendv(int coid, const void *siov, int sparts, const void *riov, int rparts)
{
    return __sc_err(__sc5(__KER_MSG_SENDV,
                          L(coid), L(siov), L(sparts), L(riov), L(rparts)));
}

/* 12: MsgSendvnc */
WEAK int MsgSendvnc_r(int coid, const void *siov, int sparts,
                      const void *riov, int rparts)
{
    return (int) __sc5(__KER_MSG_SENDVNC,
                       L(coid), L(siov), L(sparts), L(riov), L(rparts));
}

WEAK int MsgSendvnc(int coid, const void *siov, int sparts, const void *riov, int rparts)
{
    return __sc_err(__sc5(__KER_MSG_SENDVNC,
                          L(coid), L(siov), L(sparts), L(riov), L(rparts)));
}

/*
 * Flat-buffer convenience wrappers.
 * QNX kernel convention: negative "parts" count means the pointer is a
 * direct buffer of |parts| bytes (not an iov_t array).
 */

/* 11b: MsgSend — flat-buffer variant of MsgSendv */
WEAK int MsgSend_r(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes)
{
    return (int) __sc5(__KER_MSG_SENDV,
                       L(coid), L(smsg), L(-(long) sbytes), L(rmsg), L(-(long) rbytes));
}

WEAK int MsgSend(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes)
{
    return __sc_err(__sc5(__KER_MSG_SENDV,
                          L(coid), L(smsg), L(-(long) sbytes), L(rmsg),
                          L(-(long) rbytes)));
}

/* 12b: MsgSendnc — flat-buffer variant of MsgSendvnc (non-cancellable) */
WEAK int MsgSendnc_r(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes)
{
    return (int) __sc5(__KER_MSG_SENDVNC,
                       L(coid), L(smsg), L(-(long) sbytes), L(rmsg), L(-(long) rbytes));
}

WEAK int MsgSendnc(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes)
{
    return __sc_err(__sc5(__KER_MSG_SENDVNC,
                          L(coid), L(smsg), L(-(long) sbytes),
                          L(rmsg), L(-(long) rbytes)));
}

/* 15b: MsgReply — flat-buffer variant of MsgReplyv */
WEAK int MsgReply_r(int rcvid, int status, const void *msg, int bytes)
{
    return (int) __sc4(__KER_MSG_REPLYV, L(rcvid), L(status), L(msg), L(-bytes));
}

WEAK int MsgReply(int rcvid, int status, const void *msg, int bytes)
{
    return __sc_err(__sc4(__KER_MSG_REPLYV, L(rcvid), L(status), L(msg), L(-bytes)));
}

/* 16b: MsgRead — flat-buffer variant of MsgReadv */
WEAK int MsgRead_r(int rcvid, void *msg, int bytes, int offset)
{
    return (int) __sc4(__KER_MSG_READV, L(rcvid), L(msg), L(-bytes), L(offset));
}

WEAK int MsgRead(int rcvid, void *msg, int bytes, int offset)
{
    return __sc_err(__sc4(__KER_MSG_READV, L(rcvid), L(msg), L(-bytes), L(offset)));
}

/* 17b: MsgWrite — flat-buffer variant of MsgWritev */
WEAK int MsgWrite_r(int rcvid, const void *msg, int bytes, int offset)
{
    return (int) __sc4(__KER_MSG_WRITEV, L(rcvid), L(msg), L(-bytes), L(offset));
}

WEAK int MsgWrite(int rcvid, const void *msg, int bytes, int offset)
{
    return __sc_err(__sc4(__KER_MSG_WRITEV, L(rcvid), L(msg), L(-bytes), L(offset)));
}

/* 13: MsgError */
WEAK int MsgError_r(int rcvid, int err)
{
    return (int) __sc2(__KER_MSG_ERROR, L(rcvid), L(err));
}

WEAK int MsgError(int rcvid, int err)
{
    return __sc_err(__sc2(__KER_MSG_ERROR, L(rcvid), L(err)));
}

/* 14: MsgReceivev */
WEAK int MsgReceivev_r(int chid, const void *iov, int parts, void *info)
{
    return (int) __sc4(__KER_MSG_RECEIVEV, L(chid), L(iov), L(parts), L(info));
}

WEAK int MsgReceivev(int chid, const void *iov, int parts, void *info)
{
    return __sc_err(__sc4(__KER_MSG_RECEIVEV, L(chid), L(iov), L(parts), L(info)));
}

/* 14b: MsgReceive — flat-buffer variant of MsgReceivev */
WEAK int MsgReceive_r(int chid, void *msg, size_t bytes, void *info)
{
    return (int) __sc4(__KER_MSG_RECEIVEV, L(chid), L(msg), L(-(long) bytes), L(info));
}

WEAK int MsgReceive(int chid, void *msg, size_t bytes, void *info)
{
    return __sc_err(__sc4(__KER_MSG_RECEIVEV,
                          L(chid), L(msg), L(-(long) bytes), L(info)));
}

/* 15: MsgReplyv */
WEAK int MsgReplyv_r(int rcvid, int status, const void *iov, int parts)
{
    return (int) __sc4(__KER_MSG_REPLYV, L(rcvid), L(status), L(iov), L(parts));
}

WEAK int MsgReplyv(int rcvid, int status, const void *iov, int parts)
{
    return __sc_err(__sc4(__KER_MSG_REPLYV, L(rcvid), L(status), L(iov), L(parts)));
}

/* 16: MsgReadv */
WEAK int MsgReadv_r(int rcvid, const void *iov, int parts, int offset)
{
    return (int) __sc4(__KER_MSG_READV, L(rcvid), L(iov), L(parts), L(offset));
}

WEAK int MsgReadv(int rcvid, const void *iov, int parts, int offset)
{
    return __sc_err(__sc4(__KER_MSG_READV, L(rcvid), L(iov), L(parts), L(offset)));
}

/* 17: MsgWritev */
WEAK int MsgWritev_r(int rcvid, const void *iov, int parts, int offset)
{
    return (int) __sc4(__KER_MSG_WRITEV, L(rcvid), L(iov), L(parts), L(offset));
}

WEAK int MsgWritev(int rcvid, const void *iov, int parts, int offset)
{
    return __sc_err(__sc4(__KER_MSG_WRITEV, L(rcvid), L(iov), L(parts), L(offset)));
}

/* 18: MsgReadWritev (internal, 6 of 8 args via regs) */
WEAK int MsgReadWritev_r(int src_rcvid, const void *src_iov, int src_parts,
                         int src_offset, int dst_rcvid, const void *dst_iov)
{
    return (int) __sc6(__KER_MSG_READWRITEV,
                       L(src_rcvid), L(src_iov), L(src_parts),
                       L(src_offset), L(dst_rcvid), L(dst_iov));
}

/* 19: MsgInfo */
WEAK int MsgInfo_r(int rcvid, void *info)
{
    return (int) __sc2(__KER_MSG_INFO, L(rcvid), L(info));
}

WEAK int MsgInfo(int rcvid, void *info)
{
    return __sc_err(__sc2(__KER_MSG_INFO, L(rcvid), L(info)));
}

/* 20: MsgSendPulse */
WEAK int MsgSendPulse_r(int coid, int priority, int code, int value)
{
    return (int) __sc4(__KER_MSG_SEND_PULSE, L(coid), L(priority), L(code), L(value));
}

WEAK int MsgSendPulse(int coid, int priority, int code, int value)
{
    return __sc_err(__sc4(__KER_MSG_SEND_PULSE, L(coid), L(priority), L(code), L(value)));
}

/* 21: MsgDeliverEvent */
WEAK int MsgDeliverEvent_r(int rcvid, const void *event)
{
    return (int) __sc2(__KER_MSG_DELIVER_EVENT, L(rcvid), L(event));
}

WEAK int MsgDeliverEvent(int rcvid, const void *event)
{
    return __sc_err(__sc2(__KER_MSG_DELIVER_EVENT, L(rcvid), L(event)));
}

/* 22: MsgKeyData */
WEAK int MsgKeyData_r(int rcvid, int op, unsigned key, unsigned *newkey,
                      const void *iov, int parts)
{
    return (int) __sc6(__KER_MSG_KEYDATA,
                       L(rcvid), L(op), L(key), L(newkey), L(iov), L(parts));
}

WEAK int MsgKeyData(int rcvid, int op, unsigned key, unsigned *newkey,
                    const void *iov, int parts)
{
    return __sc_err(__sc6(__KER_MSG_KEYDATA,
                          L(rcvid), L(op), L(key), L(newkey), L(iov), L(parts)));
}

/* 23: MsgReadiov */
WEAK int MsgReadiov_r(int rcvid, const void *iov, int parts, int offset, int flags)
{
    return (int) __sc5(__KER_MSG_READIOV,
                       L(rcvid), L(iov), L(parts), L(offset), L(flags));
}

WEAK int MsgReadiov(int rcvid, const void *iov, int parts, int offset, int flags)
{
    return __sc_err(__sc5(__KER_MSG_READIOV,
                          L(rcvid), L(iov), L(parts), L(offset), L(flags)));
}

/* 24: MsgReceivePulsev */
WEAK int MsgReceivePulsev_r(int chid, const void *iov, int parts, void *info)
{
    return (int) __sc4(__KER_MSG_RECEIVEPULSEV, L(chid), L(iov), L(parts), L(info));
}

WEAK int MsgReceivePulsev(int chid, const void *iov, int parts, void *info)
{
    return __sc_err(__sc4(__KER_MSG_RECEIVEPULSEV, L(chid), L(iov), L(parts), L(info)));
}

/* 24b: MsgReceivePulse — flat-buffer variant of MsgReceivePulsev */
WEAK int MsgReceivePulse_r(int chid, void *pulse, size_t bytes, void *info)
{
    return (int) __sc4(__KER_MSG_RECEIVEPULSEV,
                       L(chid), L(pulse), L(-(long) bytes), L(info));
}

WEAK int MsgReceivePulse(int chid, void *pulse, size_t bytes, void *info)
{
    return __sc_err(__sc4(__KER_MSG_RECEIVEPULSEV,
                          L(chid), L(pulse), L(-(long) bytes), L(info)));
}

/* 25: MsgVerifyEvent */
WEAK int MsgVerifyEvent_r(int rcvid, const void *event)
{
    return (int) __sc2(__KER_MSG_VERIFY_EVENT, L(rcvid), L(event));
}

WEAK int MsgVerifyEvent(int rcvid, const void *event)
{
    return __sc_err(__sc2(__KER_MSG_VERIFY_EVENT, L(rcvid), L(event)));
}

/* ================================================================
 * Channels & Connections
 * ================================================================ */

/* 35: ChannelCreate */
WEAK int ChannelCreate_r(unsigned flags)
{
    return (int) __sc1(__KER_CHANNEL_CREATE, L(flags));
}

WEAK int ChannelCreate(unsigned flags)
{
    return __sc_err(__sc1(__KER_CHANNEL_CREATE, L(flags)));
}

/* 36: ChannelDestroy */
WEAK int ChannelDestroy_r(int chid)
{
    return (int) __sc1(__KER_CHANNEL_DESTROY, L(chid));
}

WEAK int ChannelDestroy(int chid)
{
    return __sc_err(__sc1(__KER_CHANNEL_DESTROY, L(chid)));
}

/* 37: ChannelConnectAttr */
WEAK int ChannelConnectAttr_r(unsigned id, void *old_attr, void *new_attr, unsigned flags)
{
    return (int) __sc4(__KER_CHANCON_ATTR, L(id), L(old_attr), L(new_attr), L(flags));
}

WEAK int ChannelConnectAttr(unsigned id, void *old_attr, void *new_attr, unsigned flags)
{
    return __sc_err(__sc4(__KER_CHANCON_ATTR, L(id), L(old_attr), L(new_attr), L(flags)));
}

/* 39: ConnectAttach */
WEAK int ConnectAttach_r(unsigned nd, int pid, int chid, unsigned index, int flags)
{
    return (int) __sc5(__KER_CONNECT_ATTACH, L(nd), L(pid), L(chid), L(index), L(flags));
}

WEAK int ConnectAttach(unsigned nd, int pid, int chid, unsigned index, int flags)
{
    return __sc_err(__sc5(__KER_CONNECT_ATTACH,
                          L(nd), L(pid), L(chid), L(index), L(flags)));
}

/* 40: ConnectDetach */
WEAK int ConnectDetach_r(int coid)
{
    return (int) __sc1(__KER_CONNECT_DETACH, L(coid));
}

WEAK int ConnectDetach(int coid)
{
    return __sc_err(__sc1(__KER_CONNECT_DETACH, L(coid)));
}

/* 41: ConnectServerInfo */
WEAK int ConnectServerInfo_r(int pid, int coid, void *info)
{
    return (int) __sc3(__KER_CONNECT_SERVER_INFO, L(pid), L(coid), L(info));
}

WEAK int ConnectServerInfo(int pid, int coid, void *info)
{
    return __sc_err(__sc3(__KER_CONNECT_SERVER_INFO, L(pid), L(coid), L(info)));
}

/* 42: ConnectClientInfo */
WEAK int ConnectClientInfo_r(int scoid, void *info, int ngroups)
{
    return (int) __sc3(__KER_CONNECT_CLIENT_INFO, L(scoid), L(info), L(ngroups));
}

WEAK int ConnectClientInfo(int scoid, void *info, int ngroups)
{
    return __sc_err(__sc3(__KER_CONNECT_CLIENT_INFO, L(scoid), L(info), L(ngroups)));
}

/* 43: ConnectFlags */
WEAK int ConnectFlags_r(int pid, int coid, unsigned mask, unsigned bits)
{
    return (int) __sc4(__KER_CONNECT_FLAGS, L(pid), L(coid), L(mask), L(bits));
}

WEAK int ConnectFlags(int pid, int coid, unsigned mask, unsigned bits)
{
    return __sc_err(__sc4(__KER_CONNECT_FLAGS, L(pid), L(coid), L(mask), L(bits)));
}

/* ================================================================
 * Threads
 * ================================================================ */

/* 46: ThreadCreate */
WEAK int ThreadCreate_r(int pid, void *func, void *arg, void *attr)
{
    return (int) __sc4(__KER_THREAD_CREATE, L(pid), L(func), L(arg), L(attr));
}

WEAK int ThreadCreate(int pid, void *func, void *arg, void *attr)
{
    return __sc_err(__sc4(__KER_THREAD_CREATE, L(pid), L(func), L(arg), L(attr)));
}

/* 47: ThreadDestroy */
WEAK int ThreadDestroy_r(int tid, int priority, void *status)
{
    return (int) __sc3(__KER_THREAD_DESTROY, L(tid), L(priority), L(status));
}

WEAK int ThreadDestroy(int tid, int priority, void *status)
{
    return __sc_err(__sc3(__KER_THREAD_DESTROY, L(tid), L(priority), L(status)));
}

/* 48: ThreadDestroyAll (internal) */
WEAK int ThreadDestroyAll_r(void)
{
    return (int) __sc0(__KER_THREAD_DESTROYALL);
}

/* 49: ThreadDetach */
WEAK int ThreadDetach_r(int tid)
{
    return (int) __sc1(__KER_THREAD_DETACH, L(tid));
}

WEAK int ThreadDetach(int tid)
{
    return __sc_err(__sc1(__KER_THREAD_DETACH, L(tid)));
}

/* 50: ThreadJoin */
WEAK int ThreadJoin_r(int tid, void **status)
{
    return (int) __sc2(__KER_THREAD_JOIN, L(tid), L(status));
}

WEAK int ThreadJoin(int tid, void **status)
{
    return __sc_err(__sc2(__KER_THREAD_JOIN, L(tid), L(status)));
}

/* 51: ThreadCancel */
WEAK int ThreadCancel_r(int tid, void (*canstub)(void))
{
    return(int) __sc2(__KER_THREAD_CANCEL, L(tid), L(canstub));
}

WEAK int ThreadCancel(int tid, void (*canstub)(void))
{
    return __sc_err(__sc2(__KER_THREAD_CANCEL, L(tid), L(canstub)));
}

/* 52: ThreadCtl */
WEAK int ThreadCtl_r(int cmd, void *data)
{
    return (int) __sc2(__KER_THREAD_CTL, L(cmd), L(data));
}

WEAK int ThreadCtl(int cmd, void *data)
{
    return __sc_err(__sc2(__KER_THREAD_CTL, L(cmd), L(data)));
}

/* ================================================================
 * Interrupts
 * ================================================================ */

/* 55: InterruptAttachThread */
WEAK int InterruptAttachThread_r(int intr, unsigned flags)
{
    return (int) __sc2(__KER_INTERRUPT_ATTACH_THREAD, L(intr), L(flags));
}

WEAK int InterruptAttachThread(int intr, unsigned flags)
{
    return __sc_err(__sc2(__KER_INTERRUPT_ATTACH_THREAD, L(intr), L(flags)));
}

/* 56: (removed — was InterruptDetachFunc) */

/* 57: InterruptDetach */
WEAK int InterruptDetach_r(int id)
{
    return (int) __sc1(__KER_INTERRUPT_DETACH, L(id));
}

WEAK int InterruptDetach(int id)
{
    return __sc_err(__sc1(__KER_INTERRUPT_DETACH, L(id)));
}

/* 58: InterruptWait */
WEAK int InterruptWait_r(int flags, const void *timeout)
{
    return (int) __sc2(__KER_INTERRUPT_WAIT, L(flags), L(timeout));
}

WEAK int InterruptWait(int flags, const void *timeout)
{
    return __sc_err(__sc2(__KER_INTERRUPT_WAIT, L(flags), L(timeout)));
}

/* 59: InterruptMask */
WEAK int InterruptMask_r(int intr, int id)
{
    return (int) __sc2(__KER_INTERRUPT_MASK, L(intr), L(id));
}

WEAK int InterruptMask(int intr, int id)
{
    return __sc_err(__sc2(__KER_INTERRUPT_MASK, L(intr), L(id)));
}

/* 60: InterruptUnmask */
WEAK int InterruptUnmask_r(int intr, int id)
{
    return (int) __sc2(__KER_INTERRUPT_UNMASK, L(intr), L(id));
}

WEAK int InterruptUnmask(int intr, int id)
{
    return __sc_err(__sc2(__KER_INTERRUPT_UNMASK, L(intr), L(id)));
}

/* ================================================================
 * Clocks & Timers
 * ================================================================ */

/* 65: ClockTime */
WEAK int ClockTime_r(int id, const void *newtime, void *oldtime)
{
    return (int) __sc3(__KER_CLOCK_TIME, L(id), L(newtime), L(oldtime));
}

WEAK int ClockTime(int id, const void *newtime, void *oldtime)
{
    return __sc_err(__sc3(__KER_CLOCK_TIME, L(id), L(newtime), L(oldtime)));
}

/* 66: ClockAdjust */
WEAK int ClockAdjust_r(int id, const void *newadj, void *oldadj)
{
    return (int) __sc3(__KER_CLOCK_ADJUST, L(id), L(newadj), L(oldadj));
}

WEAK int ClockAdjust(int id, const void *newadj, void *oldadj)
{
    return __sc_err(__sc3(__KER_CLOCK_ADJUST, L(id), L(newadj), L(oldadj)));
}

/* 67: ClockPeriod */
WEAK int ClockPeriod_r(int id, const void *newp, void *oldp, int reserved)
{
    return (int) __sc4(__KER_CLOCK_PERIOD, L(id), L(newp), L(oldp), L(reserved));
}

WEAK int ClockPeriod(int id, const void *newp, void *oldp, int reserved)
{
    return __sc_err(__sc4(__KER_CLOCK_PERIOD, L(id), L(newp), L(oldp), L(reserved)));
}

/* 68: ClockId */
WEAK int ClockId_r(int pid, int tid)
{
    return (int) __sc2(__KER_CLOCK_ID, L(pid), L(tid));
}

WEAK int ClockId(int pid, int tid)
{
    return __sc_err(__sc2(__KER_CLOCK_ID, L(pid), L(tid)));
}

/* 70: TimerCreate */
WEAK int TimerCreate_r(int clockid, const void *event)
{
    return (int) __sc2(__KER_TIMER_CREATE, L(clockid), L(event));
}

WEAK int TimerCreate(int clockid, const void *event)
{
    return __sc_err(__sc2(__KER_TIMER_CREATE, L(clockid), L(event)));
}

/* 71: TimerDestroy */
WEAK int TimerDestroy_r(int id)
{
    return (int) __sc1(__KER_TIMER_DESTROY, L(id));
}

WEAK int TimerDestroy(int id)
{
    return __sc_err(__sc1(__KER_TIMER_DESTROY, L(id)));
}

/* 72: TimerSettime */
WEAK int TimerSettime_r(int id, int flags, const void *itime, void *oitime)
{
    return (int) __sc4(__KER_TIMER_SETTIME, L(id), L(flags), L(itime), L(oitime));
}

WEAK int TimerSettime(int id, int flags, const void *itime, void *oitime)
{
    return __sc_err(__sc4(__KER_TIMER_SETTIME, L(id), L(flags), L(itime), L(oitime)));
}

/* 73: TimerInfo */
WEAK int TimerInfo_r(int pid, int id, int flags, void *info)
{
    return (int) __sc4(__KER_TIMER_INFO, L(pid), L(id), L(flags), L(info));
}

WEAK int TimerInfo(int pid, int id, int flags, void *info)
{
    return __sc_err(__sc4(__KER_TIMER_INFO, L(pid), L(id), L(flags), L(info)));
}

/* 74: TimerAlarm */
WEAK int TimerAlarm_r(int clockid, const void *itime, void *otime)
{
    return (int) __sc3(__KER_TIMER_ALARM, L(clockid), L(itime), L(otime));
}

WEAK int TimerAlarm(int clockid, const void *itime, void *otime)
{
    return __sc_err(__sc3(__KER_TIMER_ALARM, L(clockid), L(itime), L(otime)));
}

/* 75: TimerTimeout */
WEAK int TimerTimeout_r(int clockid, int flags, const void *event,
                        const void *ntime, void *otime)
{
    return (int) __sc5(__KER_TIMER_TIMEOUT,
                       L(clockid), L(flags), L(event), L(ntime), L(otime));
}

WEAK int TimerTimeout(int clockid, int flags, const void *event,
                      const void *ntime, void *otime)
{
    return __sc_err(__sc5(__KER_TIMER_TIMEOUT,
                          L(clockid), L(flags), L(event), L(ntime), L(otime)));
}

/* ================================================================
 * Synchronization
 * ================================================================ */

/* 78: SyncTypeCreate */
WEAK int SyncTypeCreate_r(unsigned type, void *sync, const void *attr)
{
    return (int) __sc3(__KER_SYNC_CREATE, L(type), L(sync), L(attr));
}

WEAK int SyncTypeCreate(unsigned type, void *sync, const void *attr)
{
    return __sc_err(__sc3(__KER_SYNC_CREATE, L(type), L(sync), L(attr)));
}

/* 79: SyncDestroy */
WEAK int SyncDestroy_r(void *sync)
{
    return (int) __sc1(__KER_SYNC_DESTROY, L(sync));
}

WEAK int SyncDestroy(void *sync)
{
    return __sc_err(__sc1(__KER_SYNC_DESTROY, L(sync)));
}

/* 80: SyncMutexLock */
WEAK int SyncMutexLock_r(void *sync)
{
    return (int) __sc1(__KER_SYNC_MUTEX_LOCK, L(sync));
}

WEAK int SyncMutexLock(void *sync)
{
    return __sc_err(__sc1(__KER_SYNC_MUTEX_LOCK, L(sync)));
}

/* 81: SyncMutexUnlock */
WEAK int SyncMutexUnlock_r(void *sync)
{
    return (int) __sc1(__KER_SYNC_MUTEX_UNLOCK, L(sync));
}

WEAK int SyncMutexUnlock(void *sync)
{
    return __sc_err(__sc1(__KER_SYNC_MUTEX_UNLOCK, L(sync)));
}

/* 82: SyncCondvarWait */
WEAK int SyncCondvarWait_r(void *sync, void *mutex)
{
    return (int) __sc2(__KER_SYNC_CONDVAR_WAIT, L(sync), L(mutex));
}

WEAK int SyncCondvarWait(void *sync, void *mutex)
{
    return __sc_err(__sc2(__KER_SYNC_CONDVAR_WAIT, L(sync), L(mutex)));
}

/* 83: SyncCondvarSignal */
WEAK int SyncCondvarSignal_r(void *sync, int all)
{
    return (int) __sc2(__KER_SYNC_CONDVAR_SIGNAL, L(sync), L(all));
}

WEAK int SyncCondvarSignal(void *sync, int all)
{
    return __sc_err(__sc2(__KER_SYNC_CONDVAR_SIGNAL, L(sync), L(all)));
}

/* 84: SyncSemPost */
WEAK int SyncSemPost_r(void *sync)
{
    return (int) __sc1(__KER_SYNC_SEM_POST, L(sync));
}

WEAK int SyncSemPost(void *sync)
{
    return __sc_err(__sc1(__KER_SYNC_SEM_POST, L(sync)));
}

/* 85: SyncSemWait */
WEAK int SyncSemWait_r(void *sync, int tryto)
{
    return (int) __sc2(__KER_SYNC_SEM_WAIT, L(sync), L(tryto));
}

WEAK int SyncSemWait(void *sync, int tryto)
{
    return __sc_err(__sc2(__KER_SYNC_SEM_WAIT, L(sync), L(tryto)));
}

/* 86: SyncCtl */
WEAK int SyncCtl_r(int cmd, void *sync, void *data)
{
    return (int) __sc3(__KER_SYNC_CTL, L(cmd), L(sync), L(data));
}

WEAK int SyncCtl(int cmd, void *sync, void *data)
{
    return __sc_err(__sc3(__KER_SYNC_CTL, L(cmd), L(sync), L(data)));
}

/* 87: SyncMutexRevive */
WEAK int SyncMutexRevive_r(void *sync)
{
    return (int) __sc1(__KER_SYNC_MUTEX_REVIVE, L(sync));
}

WEAK int SyncMutexRevive(void *sync)
{
    return __sc_err(__sc1(__KER_SYNC_MUTEX_REVIVE, L(sync)));
}

/* ================================================================
 * Scheduling
 * ================================================================ */

/* 88: SchedGet */
WEAK int SchedGet_r(int pid, int tid, void *param)
{
    return (int) __sc3(__KER_SCHED_GET, L(pid), L(tid), L(param));
}

WEAK int SchedGet(int pid, int tid, void *param)
{
    return __sc_err(__sc3(__KER_SCHED_GET, L(pid), L(tid), L(param)));
}

/* 89: SchedSet */
WEAK int SchedSet_r(int pid, int tid, int algorithm, const void *param)
{
    return (int) __sc4(__KER_SCHED_SET, L(pid), L(tid), L(algorithm), L(param));
}

WEAK int SchedSet(int pid, int tid, int algorithm, const void *param)
{
    return __sc_err(__sc4(__KER_SCHED_SET, L(pid), L(tid), L(algorithm), L(param)));
}

/* 90: SchedYield */
WEAK int SchedYield_r(void)
{
    return (int) __sc0(__KER_SCHED_YIELD);
}

WEAK int SchedYield(void)
{
    return __sc_err(__sc0(__KER_SCHED_YIELD));
}

/* 91: SchedInfo */
WEAK int SchedInfo_r(int pid, int algorithm, void *info)
{
    return (int) __sc3(__KER_SCHED_INFO, L(pid), L(algorithm), L(info));
}

WEAK int SchedInfo(int pid, int algorithm, void *info)
{
    return __sc_err(__sc3(__KER_SCHED_INFO, L(pid), L(algorithm), L(info)));
}

/* 92: SchedCtl */
WEAK int SchedCtl_r(int cmd, void *data, size_t length)
{
    return (int) __sc3(__KER_SCHED_CTL, L(cmd), L(data), L(length));
}

WEAK int SchedCtl(int cmd, void *data, size_t length)
{
    return __sc_err(__sc3(__KER_SCHED_CTL, L(cmd), L(data), L(length)));
}

/* ================================================================
 * Network (QNET internal)
 * ================================================================ */

/* 93: NetCred */
WEAK int NetCred_r(int coid, const void *info)
{
    return (int) __sc2(__KER_NET_CRED, L(coid), L(info));
}

WEAK int NetCred(int coid, const void *info)
{
    return __sc_err(__sc2(__KER_NET_CRED, L(coid), L(info)));
}

/* 94: NetVtid */
WEAK int NetVtid_r(int vtid, const void *info)
{
    return (int) __sc2(__KER_NET_VTID, L(vtid), L(info));
}

WEAK int NetVtid(int vtid, const void *info)
{
    return __sc_err(__sc2(__KER_NET_VTID, L(vtid), L(info)));
}

/* 95: NetUnblock */
WEAK int NetUnblock_r(int vtid)
{
    return (int) __sc1(__KER_NET_UNBLOCK, L(vtid));
}

WEAK int NetUnblock(int vtid)
{
    return __sc_err(__sc1(__KER_NET_UNBLOCK, L(vtid)));
}

/* 96: NetInfoscoid */
WEAK int NetInfoscoid_r(int local_scoid, int remote_scoid)
{
    return (int) __sc2(__KER_NET_INFOSCOID, L(local_scoid), L(remote_scoid));
}

WEAK int NetInfoscoid(int local_scoid, int remote_scoid)
{
    return __sc_err(__sc2(__KER_NET_INFOSCOID, L(local_scoid), L(remote_scoid)));
}

/* 97: NetSignalKill */
WEAK int NetSignalKill_r(void *sigdata, void *cred)
{
    return (int) __sc2(__KER_NET_SIGNAL_KILL, L(sigdata), L(cred));
}

WEAK int NetSignalKill(void *sigdata, void *cred)
{
    return __sc_err(__sc2(__KER_NET_SIGNAL_KILL, L(sigdata), L(cred)));
}

/* ================================================================
 * Misc
 * ================================================================ */

/* MtCtl (syscall 100) removed */
