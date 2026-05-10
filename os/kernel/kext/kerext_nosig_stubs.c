/*
 * QRV Operating System
 *
 * Pulse-based process management (replaces POSIX signals).
 *
 * pulse_notify_proc_terminated() — replaces signal_kill_process(SIGCHLD)
 * process_destroy() — replaces signal_kill_process(SIGKILL)
 *
 * (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 * SPDX-License-Identifier: Apache-2.0
 */

#include "externs.h"

/*
 * pulse_notify_proc_terminated — notify parent that a spawned process exited.
 *
 * Delivers _PULSE_CODE_PROC_TERMINATED on the parent's system channel.
 * Called from kerext_process_shutdown when a process exits.
 */
void pulse_notify_proc_terminated(tProcess *parent, tProcess *prp)
{
    if (parent == NULL || prp == NULL)
        return;

    if (parent->sys_chp == NULL) {
        /* Parent has no system channel (e.g. pid 1 during early boot) */
        return;
    }

    pulse_deliver(parent->sys_chp,
                  prp->terming_priority ? prp->terming_priority : 10,
                  _PULSE_CODE_PROC_TERMINATED,
                  (uintptr_t)prp->pid,
                  -1, 0);
}

/*
 * process_destroy — unconditionally terminate a process.
 *
 * Sets the DESTROYALL flag and forces all threads to exit.
 * Called from the debugger (KLC flag) when detaching.
 */
void process_destroy(tProcess *prp, pid_t killer_pid)
{
    tThread *thp;

    if (prp == NULL)
        return;

    (void)killer_pid;

    /* Find any active thread in the process */
    thp = prp->valid_thp;
    if (thp == NULL)
        return;

    prp->flags |= QRV_FLG_PROC_DESTROYALL;
    thp->flags |= QRV_FLG_THR_KILLSELF;
}
