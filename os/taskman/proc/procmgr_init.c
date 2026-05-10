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

#include <sys/states.h>
#include <externs.h>
#include "procmgr_internal.h"

char *procmgr_init_objects(void)
{
    tSession *sep;

    if (!(sep = _scalloc(sizeof *sep))) {
        return "No Memory";
    }
    sep->links = 1;
    sep->leader = PROCMGR_PID;
    sep->pgrp = PROCMGR_PID;
    sep->fd = -2;
    procmgr_prp->session = sep;
    return 0;
}

static int procmgr_handler(message_context_t * mctp, int code, unsigned flags, void *handle)
{
    int n = ENOSYS;
    resmgr_context_t *ctp = (resmgr_context_t *) mctp;
    union proc_msg_union_local {
        uint16_t type;
        proc_getsetid_t getsetid;
        proc_setpgid_t setpgid;
        proc_wait_t wait;
        proc_fork_t fork;
        proc_umask_t umask;
        proc_guardian_t guardian;
        proc_session_t session;
        proc_daemon_t daemon;
        proc_event_t event;
        proc_syschan_t syschan;
        proc_detach_t detach;
        proc_kill_t kill;
        sys_conf_t conf;
        sys_cmd_t syscmd;
    } *msg = (union proc_msg_union_local *) (void *) ctp->msg;

    ctp->status = 0;
    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP16(&msg->type);
    }
    switch (msg->type) {
    case _PROC_GETSETID:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_getsetid(ctp, &msg->getsetid);
        }
        break;

    case _PROC_SETPGID:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_setpgid(ctp, &msg->setpgid);
        }
        break;

    case _PROC_WAIT:
        n = procmgr_wait(ctp, &msg->wait);
        break;

    case _PROC_FORK:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_fork(ctp, &msg->fork);
        }
        break;

    case _PROC_SPAWN:
        n = procmgr_spawn(ctp, msg);
        break;

    case _PROC_POSIX_SPAWN:
        n = procmgr_pspawn(ctp, msg);
        break;

    case _PROC_UMASK:
        n = procmgr_umask(ctp, &msg->umask);
        break;

    case _PROC_GUARDIAN:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_msg_guardian(ctp, &msg->guardian);
        }
        break;

    case _PROC_SESSION:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_msg_session(ctp, &msg->session);
        }
        break;

    case _PROC_DAEMON:
        n = procmgr_msg_daemon(ctp, &msg->daemon);
        break;

    case _PROC_EVENT:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_event(ctp, &msg->event);
        }
        break;

    case _PROC_RESOURCE:
        if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
            n = EENDIAN;
        } else {
            n = procmgr_msg_resource(ctp, msg);
        }
        break;

    case _PROC_SYSCHAN:
        n = procmgr_syschan(ctp, &msg->syschan);
        break;

    case _PROC_DETACH:
        n = procmgr_msg_detach(ctp, &msg->detach);
        break;

    case _PROC_KILL:
        n = procmgr_msg_kill(ctp, &msg->kill);
        break;

    case _PROC_EXIT:
        n = procmgr_exit(ctp, (union proc_msg_union *)(void *)msg);
        break;

    case _SYS_CONF:
        n = sysmgr_conf(ctp, &msg->conf);
        break;

    case _SYS_CMD:
        n = sysmgr_cmd(ctp, &msg->syscmd);
        break;

    case _SYS_VENDOR:
        if (sys_vendor_handler_hook) {
            n = sys_vendor_handler_hook(ctp);
        }
        break;

    case _SYS_CONSOLE:
        n = sysmgr_console(ctp, (sys_console_t *)(void *)msg);
        break;

    default:
        break;
    }

    return proc_status(ctp, n);
}

/*
 * proc_term — called by the kernel (via process_threads_destroyed)
 * when the last thread in a process dies.  Fills a sigevent that
 * delivers a PROC_CODE_TERM pulse to taskman, triggering full
 * process cleanup (channels, FDs, memory, parent notification).
 */
static void proc_term(tProcess *prp, struct sigevent *evp)
{
    evp->sigev_notify = SIGEV_PULSE;
    evp->sigev_coid = PROCMGR_COID;
    evp->sigev_value.sival_int = prp->pid;
    evp->sigev_priority = prp->terming_priority ? prp->terming_priority : 10;
    evp->sigev_code = PROC_CODE_TERM;
}

static int proc_start(tProcess * prp, uintptr_t * start_ip)
{
    tThread *thp;
    struct loader_context *lcp = prp->lcp;

    if (!(thp = vector_lookup(&prp->threads, (unsigned)(lcp->ctx.tid - 1))) || thp->state != STATE_REPLY) {
        return EL3HLT;
    }

    if ((lcp->ctx.state & LC_STATE_MASK) == LC_FORK) {
        tThread *pthp;
        int tid;
        struct _thread_local_storage *tsp;
        char buff[0x100];
        struct _thread_local_storage tls;
        size_t size = 0;
        uintptr_t sp;

        if (!(lookup_rcvid(0, lcp->ctx.rcvid, &pthp)) || pthp->state != STATE_REPLY) {
            return EL3HLT;
        }
        sp = GetSp(pthp);

        tid = thp->un.lcl.tls->__tid;
        /*
         * For fork: copy the parent's TLS and stack to the child.
         * For spawn: keep the loader thread's own TLS (allocated
         * from its kernel-space stack by thread_specret).  Copying
         * a user-space parent TLS to an S-mode loader thread would
         * corrupt the tp register and break get_cpunum().
         */
        if (lcp->ctx.flags & _FORK_ASPACE) {
            tsp = thp->un.lcl.tls = pthp->un.lcl.tls;
            thp->un.lcl.stacksize = pthp->un.lcl.stacksize;
        } else {
            tsp = thp->un.lcl.tls;
        }
        if (!(lcp->ctx.flags & _FORK_ASPACE)) {
            memcpy(&tls, tsp, sizeof(tls));
#ifdef STACK_GROWS_UP
            if ((size = sp - lcp->start.stackaddr) >= sizeof(buff))
                return ENOMEM;
            memcpy(buff, (void *) lcp->start.stackaddr, size);
#else
            size = lcp->ctx.start.stackaddr;
            if (size - sp >= sizeof(buff))
                return ENOMEM;
            memcpy(buff, (void *) sp, size);
#endif
        }

        KerextLock();

        tsp->__pid = prp->pid;
        tsp->__tid = tid;
        tsp->__owner = ((unsigned)(tsp->__pid << 16) | (unsigned)tsp->__tid) & ~QRV_SYNC_WAITING;

        thp->reg = pthp->reg;
        thp->runmask = thp->default_runmask = pthp->default_runmask;

        prp->flags |= QRV_FLG_PROC_FORKED;

        if (!(lcp->ctx.flags & _FORK_ASPACE)) {
            struct vfork_info *vip;

            if (size > sizeof buff
                || !(vip = prp->vfork_info = malloc(offsetof(struct vfork_info, frame) + size))) {
                return ENOMEM;
            }
            vip->rcvid = lcp->ctx.rcvid;
            vip->tls = tls;
#ifdef STACK_GROWS_UP
            vip->frame_base = (void *) lcp->start.stackaddr;
#else
            vip->frame_base = (void *) sp;
#endif
            vip->frame_size = (unsigned)size;
            memcpy(vip->frame, buff, size);
        }

        if (!(lcp->ctx.flags & _FORK_NOZOMBIE)) {
            prp->flags &= ~QRV_FLG_PROC_NOZOMBIE;
        }
        // Don't allow anything to change the IP
        thp->flags |= QRV_FLG_THR_KERERR_SET;
        return EOK;
    }

    if (lcp->ctx.flags & SPAWN_EXEC) {
        struct _thread_local_storage *tsp = thp->un.lcl.tls;

        /* make sure to propagate QRV_FLG_PROC_NOZOMBIE for execs */
        if (prp->flags & QRV_FLG_PROC_NOZOMBIE)
            lcp->ctx.flags |= SPAWN_NOZOMBIE;

        tsp->__pid = lcp->ctx.ppid;
        tsp->__owner = ((unsigned)(tsp->__pid << 16) | (unsigned)tsp->__tid) & ~QRV_SYNC_WAITING;
    }
    KerextLock();

    if (lcp->msg.spawn.i.parms.flags & SPAWN_EXPLICIT_CPU) {
        unsigned runmask;

        // Runmask has already been validated in loader_load
        runmask = lcp->msg.spawn.i.parms.runmask;
        thp->runmask = thp->default_runmask = ~runmask;
    } else {
        tThread *pthp;

        // Look up spawning thread and get its runmask
        if (!(lookup_rcvid(0, lcp->ctx.rcvid, &pthp)) || pthp->state != STATE_REPLY) {
            // I'm not sure how we could ever get here.
#ifndef NDEBUG
            crash();
#endif
        } else {
            thp->default_runmask = pthp->default_runmask;
            if (lcp->ctx.flags & SPAWN_EXEC) {
                /*
                 * Both masks are propagated as is across
                 * exec() so no changes are made (replacement
                 * vs parent / child relationship).
                 */
                thp->runmask = pthp->runmask;
            } else {
                thp->runmask = pthp->default_runmask;
            }
        }
    }

    *start_ip = lcp->ctx.start.start_ip;
    prp->initial_sp = lcp->ctx.start.start_sp;

    // Don't allow anything to change the IP
    thp->flags |= QRV_FLG_THR_KERERR_SET;

    // Propagate zombie inhibition
    if (!(lcp->ctx.flags & SPAWN_NOZOMBIE)) {
        prp->flags &= ~QRV_FLG_PROC_NOZOMBIE;
    }
    // If created under a debugger, arrange to stop before running
    if (lcp->ctx.flags & SPAWN_HOLD) {
        stop_threads(prp, 0, 0);
        prp->flags |= QRV_FLG_PROC_STOPPED;
    }
    // Same idea, but kernel debugging
    if ((lcp->ctx.flags & SPAWN_DEBUG)) {
        (void) kdebug_watch_entry(&prp->kdebug, lcp->ctx.start.start_ip);
    }

    return EOK;
}

static int proc_core_code;

static int proc_core(tProcess * prp, struct sigevent *evp)
{
    if (prp->flags & (QRV_FLG_PROC_NOCOREDUMP | QRV_FLG_PROC_LOADING)) {
        return 0;
    }

    switch (prp->siginfo.si_signo) {
    case SIGQUIT:
    case SIGILL:
    case SIGTRAP:
    case SIGABRT:
    case SIGEMT:
    case SIGFPE:
    case SIGBUS:
    case SIGSEGV:
    case SIGSYS:
    case SIGXCPU:
    case SIGXFSZ:
        /*
         * These signals should generate a dump file....
         */
        evp->sigev_notify = SIGEV_PULSE;
        evp->sigev_coid = PROCMGR_COID;
        evp->sigev_value.sival_int = prp->pid;
        evp->sigev_priority = prp->terming_priority;
        evp->sigev_code = (short)proc_core_code;
        return 1;

    default:
        break;
    }
    return 0;
}

static int proc_stop_or_cont(tProcess * prp, int signo, int sigcode, int sigval, int sender,
                             struct sigevent *evp)
{
    tProcess *parent;
    struct wait_entry *wap;
    int type;

    parent = prp->parent;
    if (parent == NULL)
        return 0;
    wap = parent->wap;
    type = (signo == SIGCONT) ? WCONTINUED : WSTOPPED;
    for (;;) {
        if (wap == NULL)
            return 0;
        if (wap->options & type)
            break;
        wap = wap->next;
    }

    evp->sigev_notify = SIGEV_PULSE;
    evp->sigev_coid = PROCMGR_COID;
    evp->sigev_value.sival_int = prp->pid;
    evp->sigev_priority = prp->terming_priority;
    evp->sigev_code = (signo == SIGCONT) ? PROC_CODE_CONT : PROC_CODE_STOP;
    return 1;
}

void procmgr_init(void)
{
    message_attr_t mattr;
    struct _server_info info;

    procmgr_context_init();

    pulse_attach(dpp, 0, PROC_CODE_TERM, procmgr_term, NULL);
    pulse_attach(dpp, 0, PROC_CODE_STOP, procmgr_stop_or_cont, NULL);
    pulse_attach(dpp, 0, PROC_CODE_CONT, procmgr_stop_or_cont, NULL);

    proc_core_code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, procmgr_coredump, NULL);
    (void) ConnectServerInfo(SYSMGR_PID, PROCMGR_COID, &info);
    procmgr_scoid = info.scoid;

    procmgr.process_threads_destroyed = proc_term;
    procmgr.process_start = proc_start;
    procmgr.process_coredump = proc_core;
    procmgr.process_stop_or_cont = proc_stop_or_cont;
    procmgr.process_stack_code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, procmgr_stack, 0);

    // Redirect _PROCMGR_* messages to proc handler
    memset(&mattr, 0x00, sizeof(mattr));
    mattr.flags = MSG_FLAG_CROSS_ENDIAN;
    message_attach(dpp, &mattr, _SYSMGR_BASE, _SYSMGR_MAX, procmgr_handler, NULL);
    message_attach(dpp, &mattr, _PROCMGR_BASE, _PROCMGR_MAX, procmgr_handler, NULL);

    (void) procmgr_init_objects();
}
