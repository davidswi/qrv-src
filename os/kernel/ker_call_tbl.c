/*
 * QRV Operating System.
 * Copyright (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the Licenses/ directory at the project top for license texts.
 */

#include "externs.h"
#include "ker_call_tbl.h"

int kdecl(*ker_call_table[]) () = {
    MK_KERTABLE(ker)
};

int kdecl ker_bad(tThread * act, struct kerargs_null *kap)
{
    crash_halt("ker_bad: unimplemented syscall %d (pid=%d tid=%d)",
               (int)REGTYPE(&act->reg), act->process->pid, act->tid + 1);
    return ENOSYS;
}

/*
 * Weak aliases for kernel call handlers not yet compiled.
 * When a ker_*.c file is added to the build, its strong definition
 * overrides the weak alias automatically.
 */
#pragma weak ker_net_cred = ker_bad
#pragma weak ker_net_vtid = ker_bad
#pragma weak ker_net_unblock = ker_bad
#pragma weak ker_net_infoscoid = ker_bad
#pragma weak ker_net_signal_kill = ker_bad
