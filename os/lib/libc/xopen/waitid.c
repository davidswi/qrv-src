/*
 * waitid — wait for a child process to change state.
 *
 * First checks the per-process exit record buffer (populated by the
 * system thread from PROC_CODE_CHILD_EXITED pulses).  If a matching
 * record is found, returns immediately — no procmgr round-trip.
 *
 * If the buffer has no match, falls through to the procmgr _PROC_WAIT
 * path which handles ECHILD, child enumeration, and deferred replies
 * for children that haven't exited yet.
 *
 * SPDX-License-Identifier: Apache-2.0 + QNX-QCL-2.0
 */

#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/qrv_core.h>
#include <sys/procmsg.h>

/* From syschan_init.c */
extern int __qrv_syschan_chid;
extern pid_t __qrv_wait_collect(pid_t wait_pid, int idtype, int options, int *status_out);

int
waitid(idtype_t idtype, id_t id, siginfo_t *infop, int options)
{
    /*
     * NYI: check the user-space exit record buffer first (populated by
     * the system thread from PROC_CODE_CHILD_EXITED pulses).  Currently
     * disabled because the buffer and the procmgr zombie are independent
     * — consuming from the buffer leaves the zombie, causing waitpid()
     * to report the same exit twice.  Needs a PROC_CODE_COLLECTED pulse
     * back to procmgr to reap the zombie after buffer consumption.
     *
     * The pulse + buffer infrastructure is in syschan_init.c, ready
     * for when we eliminate the zombie path entirely.
     */

#if 0
    if (__qrv_syschan_chid >= 0) {
        int wstatus;
        pid_t cpid = __qrv_wait_collect((pid_t)id, (int)idtype,
                                        WNOHANG, &wstatus);
        if (cpid > 0) {
            if (infop) {
                memset(infop, 0, sizeof(*infop));
                infop->si_signo = SIGCHLD;
                infop->si_code = CLD_EXITED;
                infop->si_pid = cpid;
                infop->si_status = (wstatus >> 8) & 0xFF;
            }
            return 0;
        }
    }
#endif

    /*
     * Go to procmgr.  This handles:
     *   - ECHILD (no children at all)
     *   - Children that are still running (deferred reply)
     *   - WNOHANG with no exited children
     *   - P_PGID matching
     */
    proc_wait_t msg;
    iov_t       iov[2];

    msg.i.type = _PROC_WAIT;
    msg.i.idtype = idtype;
    msg.i.id = id;
    msg.i.options = options;
    SETIOV(iov + 0, &msg.i, sizeof msg.i);
    SETIOV(iov + 1, infop, sizeof *infop);
    return MsgSendv(PROCMGR_COID, iov + 0, 1, iov + 1, infop ? 1 : 0);
}
