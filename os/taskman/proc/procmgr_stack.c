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
#include "procmgr_internal.h"

static unsigned thread_stack_prot = PROT_READ | PROT_WRITE;

int procmgr_stack(message_context_t * ctp, int code, unsigned flags, void *handle)
{
    union sigval value = ctp->msg->pulse.value;
    tProcess *prp;
    pid_t pid;
    int tid;
    struct _thread_attr attr;
    int status;


    if (StackWaitInfo(value, &pid, &tid, &attr) == -1) {
        return 0;
    }
    status = EL2HLT;
    if ((prp = proc_lookup_pid(pid))) {
        if (proc_wlock_adp(prp) != 0) {
            crash();
        }
        ProcessBind(prp->pid);

        if (attr.guardsize == ~0U) {
            (void) memmgr.munmap(prp, (uintptr_t) attr.stackaddr, attr.stacksize, 0);
            status = EOK;
        } else {
            unsigned mmap_flags;

            mmap_flags = MAP_PRIVATE | MAP_ANON | MAP_STACK | MAP_NOINIT;
            status = memmgr.mmap(prp, 0, attr.stacksize + attr.guardsize,
                                 (int)thread_stack_prot, (int)mmap_flags, 0,
                                 attr.guardsize, __PAGESIZE, attr.prealloc, NOFD,
                                 &attr.stackaddr, &attr.stacksize);
            if (status == ENOMEM) {
                status = EAGAIN;
            }
        }

        ProcessBind(0);
        proc_unlock_adp(prp);
    }

    (void) StackCont(pid, tid, status, &attr);
    return 0;
}


void procmgr_stack_executable(int enable)
{
    if (enable) {
        thread_stack_prot |= PROT_EXEC;
    } else {
        thread_stack_prot &= ~(unsigned)PROT_EXEC;
    }
}
