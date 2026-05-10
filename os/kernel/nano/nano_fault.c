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
 * Fault handling routines.
 *
 * Extracted from nano_signal.c during signal subsystem removal.
 * Faults no longer queue signals — they either notify the debugger
 * or kill the faulting thread directly.
 */

#include "externs.h"


/*
 * deliver_fault — handle a CPU fault on a user thread.
 *
 * Without signals, a fault that reaches this point (i.e. no debugger
 * caught it) is fatal: we mark the thread for destruction and record
 * the fault info in the process siginfo (used by waitpid exit status).
 */
void rdecl deliver_fault(tThread *thp, siginfo_t *info)
{
    tProcess *prp = thp->process;

    /*
     * Record fault info in prp->siginfo so that the parent can
     * retrieve it via ProcessWait / waitpid.
     */
    prp->siginfo.si_signo = info->si_signo;
    prp->siginfo.si_code = info->si_code;
    prp->siginfo.si_fltno = info->si_fltno;
    prp->siginfo.si_addr = info->si_addr;
    prp->siginfo.si_fltip = info->si_fltip;
    prp->siginfo.si_status = info->si_signo;
    prp->siginfo.si_pid = prp->pid;

    /* Kill all threads in the process.  thread_destroyall marks
     * every thread with DETACHED | KILLSELF.  We must also
     * force-unblock non-active threads (e.g. system thread blocked
     * in MsgReceivePulse) so their KILLSELF gets processed. */
    thread_destroyall(thp);

    {
        int tid;
        tThread *t;
        for (tid = 0; tid < prp->threads.nentries; ++tid) {
            if (VECP(t, &prp->threads, tid) && t != thp) {
                force_ready(t, _FORCE_KILL_SELF);
                thread_destroy(t);
            }
        }
    }
}


/*
 * kdebug_enter — enter the kernel debugger (if attached).
 *
 * Unchanged from the original; not signal-related.
 */
unsigned kdebug_enter(tProcess *prp, unsigned sigcode, CPU_REGISTERS *reg)
{
    struct kdebug_callback *funcs;
    unsigned (*func)(struct kdebug_entry *entry, unsigned sigcode, void *reg);

    if ((funcs = privateptr->kdebug_call) && (func = funcs->fault_entry)) {
        if (!prp && alives[get_cpunum()]) {
            prp = sysmgr_prp;
        }
        sigcode = func(prp ? &prp->kdebug : 0, sigcode, reg);
        return sigcode;
    }
    if (sigcode & (SIGCODE_FATAL | SIGCODE_PROC)) {
        /* when we *have* to have some sort of kernel debugger */
        shutdown(sigcode, reg);
        return 0;
    }
    /* when we can ignore the fault */
    return sigcode;
}


/*
 * usr_fault — a thread faulted in user space.
 *
 * code_signo = signo | (si_code << 8) | (fault_num << 16)
 *
 * If a debugger is attached, it gets first crack.  Otherwise
 * the fault is fatal: record info and kill the thread.
 */
void rdecl usr_fault(int code_signo, tThread *thp, uintptr_t addr)
{
    tProcess *prp;
    siginfo_t info;

    if (thp->flags & QRV_FLG_THR_V86) {
        lock_kernel();
        thp->flags &= ~QRV_FLG_THR_V86;
        kererr(thp, EFAULT);
        return;
    }

    prp = thp->process;

    info.si_signo = SIGCODE_SIGNO(code_signo);
    info.si_code = SIGCODE_CODE(code_signo);
    info.si_fltno = SIGCODE_FAULT(code_signo);
    info.si_bdslot = (code_signo & SIGCODE_BDSLOT) ? 1 : 0;
    info.si_addr = (void *)addr;
    info.si_fltip = (void *)KIP(thp);

    /* Faults should always be faults */
    if (info.si_code <= SI_USER) {
        crash();
    }

    /* Check if being debugged */
    if (prp->debugger) {
        lock_kernel();
        /* If debugger stops the process, don't deliver the fault */
        if (debug_thread_fault(thp, &info)) {
            return;
        }
    }

    lock_kernel();
    deliver_fault(thp, &info);
}
