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
#include <sys/memmsg.h>

struct kerargs_stack_cont {
    pid_t pid;
    int tid;
    int err;
    struct _thread_attr *attr;
};

static void kerext_stack_cont(void *data)
{
    struct kerargs_stack_cont *kap = data;
    tProcess *prp;
    tThread *act = get_active_thread(get_cpunum()), *thp;

    // Verify the target process and thread exists.
    if ((prp = lookup_pid(kap->pid)) == NULL ||
        (thp = vector_lookup2(&prp->threads, (unsigned)(kap->tid - 1))) == NULL ||
        (thp->state != STATE_STACK)) {
        kererr(act, ESRCH);
        return;
    }

    lock_kernel();
    if (kap->err) {
        thp->status = (void *)(intptr_t) kap->err;
        thp->flags |= (QRV_FLG_THR_KILLSELF | QRV_FLG_THR_ONLYME);
    } else {
        struct _thread_attr *attr = kap->attr;

        thp->un.lcl.stackaddr = attr->stackaddr;
        thp->un.lcl.stacksize = attr->stacksize;
        if (thp->flags & QRV_FLG_THR_WAAA) {
            thp->flags |= QRV_FLG_THR_ALLOCED_STACK;
        } else {
            thp->flags &= ~QRV_FLG_THR_ALLOCED_STACK;
        }
    }
    ready(thp);
    SETKSTATUS(act, EOK);
}

int StackCont(pid_t pid, int tid, int err, struct _thread_attr *attr)
{
    struct kerargs_stack_cont data;

    data.pid = pid;
    data.tid = tid;
    data.err = err;
    data.attr = attr;
    return (int)__Ring0(kerext_stack_cont, &data);
}

struct kerargs_stack_wait_info {
    union sigval value;
    pid_t *ppid;
    int *ptid;
    struct _thread_attr *attr;
};

static void kerext_stack_wait_info(void *data)
{
    struct kerargs_stack_wait_info *kap = data;
    int id;
    tProcess *prp;
    tThread *thp;
    int ret;

    ret = -1;
    if ((id = SYNC_PINDEX(kap->value.sival_int)) < process_vector.nentries &&
        (prp = VECP(prp, &process_vector, id)) &&
        SYNC_PINDEX(kap->value.sival_int) == PINDEX(prp->pid) &&
        (thp = vector_lookup2(&prp->threads, SYNC_TID(kap->value.sival_int))) &&
        (thp->state == STATE_STACK)) {
        struct _thread_attr *attr = kap->attr;

        *kap->ppid = prp->pid;
        *kap->ptid = (int)(thp->tid + 1);
        attr->stackaddr = thp->un.lcl.stackaddr;
        attr->stacksize = thp->un.lcl.stacksize;
        if (thp->flags & QRV_FLG_THR_WAAA) {
            attr->flags = (int)(uintptr_t) thp->next.thread;
            attr->guardsize = (unsigned)(uintptr_t) thp->prev.thread;
            attr->prealloc = (unsigned)(uintptr_t) thp->status;
        } else {
            attr->flags = 0;
            attr->prealloc = 0;
            attr->guardsize = ~0U;
        }

        ret = 0;
    }
    lock_kernel();
    SETKSTATUS(get_active_thread(get_cpunum()), ret);
}

int StackWaitInfo(union sigval value, pid_t * ppid, int *ptid, struct _thread_attr *attr)
{
    struct kerargs_stack_wait_info data;

    data.value = value;
    data.ppid = ppid;
    data.ptid = ptid;
    data.attr = attr;
    return (int)__Ring0(kerext_stack_wait_info, &data);
}

#include "ksymtab.h"
EXPORT_SYMBOL(StackCont);
EXPORT_SYMBOL(StackWaitInfo);
