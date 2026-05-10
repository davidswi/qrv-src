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

#include <unistd.h>
#include <setjmp.h>
#include "externs.h"

#define XFER_IOV_NUM		32  /* Number of iov's to copy at a time */
#define XFER_IOV_LIMIT		((4*1024*1024)/8)   /* Maximum number of iov allowed */

#define XFER_PREEMPT(act)	if(NEED_PREEMPT(act)) { xfer_preempt(act); }

jmp_buf *xfer_env;

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
/*
 * This routine is used by the preemption to restore thread state for xfer
 *	kernel is locked before this rutine is entered.
 *
 */
void xfer_restorestate(tThread * act)
{
    tThread *thp;

    lock_kernel();
    if (act->internal_flags & QRV_ITF_MSG_DELIVERY) {
        act->internal_flags &= ~QRV_ITF_MSG_DELIVERY;

        /* AsyncMsg store a cop in act->restart */
        if (act->restart && ((tConnect *) (act->restart))->type == TYPE_CONNECTION) {
            ((tConnect *) (act->restart))->cd =
                (struct _asyncmsg_connection_descriptor *) act->args.ms.rparts;
            return;
        }

        if ((thp = act->blocked_on)) {
            act->blocked_on = 0;
#ifndef NDEBUG
            if ((TYPE_MASK(thp->type) != TYPE_THREAD) && (TYPE_MASK(thp->type) != TYPE_VTHREAD)) {
                kprintf("\nWrong type: thp %p type %x act %p act->state %x act->type %x\n", thp,
                        thp->type, act, act->state, act->type);
                return;
            }
#endif
            if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
                thp->internal_flags &= ~QRV_ITF_MSG_DELIVERY;
                if (thp->internal_flags & QRV_ITF_MSG_FORCE_RDY) {
                    force_ready(thp, KSTATUS(thp));
                    thp->internal_flags &= ~QRV_ITF_MSG_FORCE_RDY;
                }
            } else {
#ifndef NDEBUG
//                  kprintf("\nblocked thread has not set flag in restart act %x thp %x state %x type %x\n",act,thp,thp->state,thp->type);
#endif
            }
        } else {
#ifndef NDEBUG
            kprintf("\nrestart:  %p %p\n", act, thp);
#endif
        }
    }
}
#endif

/*
 * This routine is used by the XFER_PREEMPT macro in xfermsg()
 *
 */
static void xfer_preempt(tThread * thp)
{
    lock_kernel();
    if (get_inkernel() & INKERNEL_SPECRET) {
        unspecret_kernel();
    } else {
        CRASHCHECK(TYPE_MASK(thp->type) != TYPE_THREAD);
        SETKIP(thp, KIP(thp) - KER_ENTRY_SIZE);
    }
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
    xfer_restorestate(thp);
#endif
    SET_XFER_HANDLER(NULL);
    __ker_exit();
}

/*
 * This routine is called when the kernel wants to preempt
 * a thread in the middle of a message pass. The current
 * position should be saved so when we restart, it the
 * message pass can continue where it left off. The restart
 * must verify that it is the origional threads to allow the
 * restart to occur.
 * On entry:
 *   thp
 *      thread to preempt (May not be active)
 *
 *   thp->restart
 *      thread that was the source of the message pass
 *
 *   thp->restart->args.ms.msglen
 *      Number of bytes that have been sucessfully transfered
 *
 * On Exit:
 *   thp->restart->args.ms.msglen
 *      Updated using regs to more accurate number (if possible)
 */
void xfer_restart(tThread * thp, CPU_REGISTERS * regs)
{
    if ((thp = thp->restart)) {
        thp->args.ms.msglen += xferiov_pos(regs);
    }
    __ker_exit();
}

void xfer_async_restart(tThread * thp, CPU_REGISTERS * regs)
{
    thp->args.ms.msglen += xferiov_pos(regs);
    __ker_exit();
}

/*
 * This is the main message passing function.
 *
 * This function will map other processes address spaces as
 * nessessary to allow the lower level xferiov() to transfer
 * the data. It also converts negative parts into a single
 * iov, so the xferiov() doesn't have to worry about this.
 *
 * memmgr.aspace() may be called to change the current address
 * space for more efficent transfers. The caller must be aware
 * that when this function returns, the address space may have
 * been changed.
 *
 * memmgr.map_xfer() will be called to map addresses. The first
 * time it is called, lo and hi will be zero. Each time it is called
 * after that, it must be called with the same prp and aspace_prp,
 * and the previous lo and hi mappings to allow the memory manager
 * to perform cleanup if nessessary before mapping the new translation.
 * Before this function exits and if a non-zero translation from
 * a memmgr.map_xfer() was returned, a zero sized call memmgr.map_xfer()
 * will be called to let the memory manager have a chance to clean up.
 *
 * On entry:
 *   dthp
 *      Destination thread
 *
 *   dthp->args.ms.sparts
 *      If negative, if msg is a pointer to a buffer, else pointer to iov_t.
 *
 *   dthp->args.ms.smsg
 *      iov_t if sparts is positive, buffer if sparts is negative
 *
 *   doff
 *      Number of bytes to skip in destination before starting xfer
 *
 *   sthp
 *      Source thread
 *
 *   sthp->args.ms.sparts
 *      If negative, if msg is a pointer to a buffer, else pointer to iov_t.
 *
 *   sthp->args.ms.smsg
 *      iov_t if sparts is positive, buffer if sparts is negative
 *
 *   soff
 *      Number of bytes to skip in source before starting xfer
 *
 * On Exit (return == 0) success:
 *   sthp->args.ms.msglen
 *      Number of bytes accually transfered
 *
 * On Exit (return != 0) Failed:
 *      XFER_SRC_FAULT   Fault in source side
 *      XFER_DST_FAULT   Fault in destination side
 *
 * On Exit (preempted) restarted:
 *   dthp->restart
 *      Destination thread, has pointer to source thread
 *      so it can verify the message pass can continue.
 *
 *   sthp->args.ms.msglen
 *      Number of bytes that have been sucessfully transfered
 */

#define	XFER_FAULTRET(fault)							\
		SET_XFER_HANDLER(0);							\
		get_active_thread(get_cpunum())->restart = 0;					\
		return fault

#define BOUNDARY_CHECK(bound, iov, parts, fault) 		\
	if(xfer_memchk(bound, iov, (size_t)(parts)) != 0) {		\
		XFER_FAULTRET(fault);							\
	}

#define OFFSET_SKIP(off, iov, iovparts)					\
	while(off >= GETIOVLEN(iov)) {						\
		off -= (unsigned)GETIOVLEN(iov);				\
		if(--iovparts == 0) { 							\
			SET_XFER_HANDLER(0);						\
			return 0;									\
		}												\
		++iov;											\
	}

#define OFFSET_SKIP_BR(off, iov, iovparts)				\
	do{													\
		while(off >= GETIOVLEN(iov)) {					\
			off -= (unsigned)GETIOVLEN(iov);			\
			if(--iovparts == 0)break;					\
			++iov;										\
		}												\
		SET_XFER_HANDLER(0);							\
	}while(0)


int xfermsg(tThread * dthp, tThread * sthp, unsigned doff, unsigned soff)
{
    iov_t *dst, *src;
    int dparts, sparts;
    tProcess *prp, *sprp, *dprp;
    unsigned sflags, dflags;
    int status;
    iov_t diov[1], siov[1];

    XFER_PREEMPT(get_active_thread(get_cpunum()));

    /* If restarted, and threads match, continue where we left off */
    if (dthp->restart != sthp || sthp->restart != sthp || sthp->args.ms.dthp != dthp) {
        sthp->args.ms.msglen = 0;
        sthp->args.ms.dthp = dthp;
        // CAREFUL!  The above operations have to happen before dthp->restart gets updated
        // here.  The compiler can rearrange code, and if it rearranges the assignment to
        // dthp->restart so that it comes before the above, a preemption at a bad time can lead
        // to failure in the xfer.  We need to keep the compiler from rearranging things
        // here, hence we use atomic_order().
        atomic_order(sthp->restart = dthp->restart = sthp);
    } else {
        soff += sthp->args.ms.msglen;
        doff += sthp->args.ms.msglen;
    }

    /* Special case for 1 part source messages. */
    if ((sparts = (int)sthp->args.ms.sparts) == 0) {
        return 0;
    }

    if (sparts < 0) {
        SETIOV(siov, sthp->args.ms.smsg, -sparts);
        src = siov;
        sparts = 1;
        sflags = MAPADDR_FLAGS_IOVKERNEL;
    } else {
        if (sparts > XFER_IOV_LIMIT) {
            return XFER_SRC_FAULT;
        }
        src = sthp->args.ms.smsg;
        sflags = 0;
    }

    if (sthp->process->pid == SYSMGR_PID) {
        sflags |= MAPADDR_FLAGS_SYSPRP;
    }
    sprp = sthp->aspace_prp;

    /* Same special case for 1 part dst messages */
    if ((dparts = dthp->args.ms.rparts) == 0) {
        return 0;
    }

    if (dparts < 0) {
        SETIOV(diov, dthp->args.ms.rmsg, -dparts);
        dst = diov;
        dparts = 1;
        dflags = MAPADDR_FLAGS_WRITE | MAPADDR_FLAGS_IOVKERNEL;
    } else {
        if (dparts > XFER_IOV_LIMIT) {
            return XFER_DST_FAULT;
        }
        dst = dthp->args.ms.rmsg;
        dflags = MAPADDR_FLAGS_WRITE;
    }

    if (dthp->process->pid == SYSMGR_PID) {
        dflags |= MAPADDR_FLAGS_SYSPRP;
    }
    dprp = dthp->aspace_prp;

    prp = aspaces_prp[get_cpunum()];

    /*
     * In original QNX, all server/loader threads are in pid 1
     * (procnto) and use ProcessBind to set aspace_prp when they
     * need cross-aspace access.  In QRV, threads can run directly
     * in child processes (e.g. loader_load via ThreadCreate_r),
     * so aspace_prp is NULL even though the thread's process
     * differs from the currently loaded address space.
     *
     * Detect this and set sprp/dprp to the thread's process so
     * the cross-aspace transfer logic kicks in.
     */
    if (!sprp && sthp->process != prp) {
        sprp = sthp->process;
    }
    if (!dprp && dthp->process != prp) {
        dprp = dthp->process;
    }

    /* Find the translation or change address spaces as nessessary */
    /*
     * dst_aspace  src_aspace  aspace  <=> aspace
     *    1            2       !(1|2)      1 could not happen (for pipe case, prepare the aspace in read_writev)
     *    1            NULL    !1          1
     *    1            2       2           2(NC)*   ++
     *    1            1       1           1(NC)
     *    1            2       1           1(NC)*
     *    1            NULL    1           1(NC)
     *    NULL         NULL    any         same(NC)
     *    NULL         2       2           2(NC)
     *    NULL         2       !2          2
     */
    if (dprp) {
        if (sprp == prp) {
            if (dprp != prp) {
                iov_t iovlist[XFER_IOV_NUM];
                int parts;
                int nbytes;

                /* Check for a src offset and skip over it. */
                if (soff) {
                    OFFSET_SKIP(soff, src, sparts);
                }

                do {
                    XFER_PREEMPT(get_active_thread(get_cpunum()));
                    SET_XFER_HANDLER(&xfer_dst_handlers);
                    parts = sizeof iovlist / sizeof *iovlist;
                    nbytes =
                        memmgr.map_xfer(prp, dprp, (iov_t **) & dst, &dparts, (int *)&doff, iovlist, &parts,
                                        dflags);
                    if (nbytes <= 0) {
                        if (nbytes == 0) {
                            break;
                        } else {
                            XFER_FAULTRET(XFER_DST_FAULT);
                        }
                    }
                    dflags |= MAPADDR_FLAGS_NOTFIRST;

                    SET_XFER_HANDLER(&xfer_src_handlers);
                    if ((status = xferiov(sthp, iovlist, src, parts, sparts, 0, soff)) != 0) {
                        XFER_FAULTRET(status);
                    }
                    if (dparts == 0) {
                        break;
                    }
                    soff += (unsigned)nbytes;
                    OFFSET_SKIP_BR(soff, src, sparts);
                } while (sparts);
                SET_XFER_HANDLER(0);
                return 0;
            } else {            /* end for (dprp != prp) */
                /* sprp == dprp == prp */
            }
        } else if (sprp) {      /* end for (sprp == prp) */
            iov_t iovlist[XFER_IOV_NUM];
            int parts;
            int nbytes;


            /* Check for a dst offset and skip over it. */
            if (doff) {
                OFFSET_SKIP(doff, dst, dparts);
            }


            do {
                XFER_PREEMPT(get_active_thread(get_cpunum()));
                SET_XFER_HANDLER(&xfer_src_handlers);

                parts = sizeof iovlist / sizeof *iovlist;
                nbytes =
                    memmgr.map_xfer(prp, sprp, (iov_t **) & src, &sparts, (int *)&soff, iovlist, &parts,
                                    sflags);

                if (nbytes <= 0) {
                    if (nbytes == 0) {
                        break;
                    } else {
                        XFER_FAULTRET(XFER_SRC_FAULT);
                    }
                }
                sflags |= MAPADDR_FLAGS_NOTFIRST;

                if ((status = xferiov(sthp, dst, iovlist, dparts, parts, doff, 0)) != 0) {
                    XFER_FAULTRET(status);
                }
                if (sparts == 0) {
                    break;
                }
                doff += (unsigned)nbytes;
                OFFSET_SKIP_BR(doff, dst, dparts);

            } while (dparts);
            SET_XFER_HANDLER(0);
            return 0;
        } else {                /* end for (sprp) */
            if (dprp != prp) {
                lock_kernel();
                memmgr.aspace(dprp, &aspaces_prp[get_cpunum()]);
                unlock_kernel();
                XFER_PREEMPT(get_active_thread(get_cpunum()));
            }
        }
    } else {
        if (sprp != prp) {
            if (sprp) {
                lock_kernel();
                memmgr.aspace(sprp, &aspaces_prp[get_cpunum()]);
                unlock_kernel();
                XFER_PREEMPT(get_active_thread(get_cpunum()));
            }
        }
    }


    /* Check for a dst offset and skip over it. */
    if (doff) {
        SET_XFER_HANDLER(&xfer_dst_handlers);
        OFFSET_SKIP(doff, dst, dparts);
    }

    SET_XFER_HANDLER(&xfer_src_handlers);

    /* Check for a src offset and skip over it. */
    if (soff) {
        OFFSET_SKIP(soff, src, sparts);
    }

    status = xferiov(sthp, dst, src, dparts, sparts, doff, soff);


    SET_XFER_HANDLER(0);
    return status;
}

/* for aysnc msg receive */
int rcvmsg(tThread * dthp, tProcess * sprp, void *destp, int destparts, void *srcp, int srcparts)
{
    iov_t *dst, *src;
    int sparts, dparts;
    tProcess *dprp;
    unsigned sflags;
    int status;
    iov_t diov[1], siov[1];
    unsigned soff, doff;

    /* restart check */
    soff = doff = dthp->args.ms.msglen;

    if (srcparts == 0 || destparts == 0) {
        return 0;
    }

    /* Special case for 1 part source messages. */
    if (srcparts < 0) {
        SETIOV(siov, srcp, -srcparts);
        src = siov;
        sparts = 1;
        sflags = MAPADDR_FLAGS_IOVKERNEL;
    } else {
        if (srcparts > XFER_IOV_LIMIT) {
            return XFER_SRC_FAULT;
        }
        src = srcp;
        sparts = srcparts;
        sflags = 0;
    }

    /* Same special case for 1 part dst messages */
    if (destparts < 0) {
        SETIOV(diov, destp, -destparts);
        dst = diov;
        dparts = 1;
    } else {
        if (destparts > XFER_IOV_LIMIT) {
            return XFER_DST_FAULT;
        }
        dst = destp;
        dparts = destparts;
    }

    dprp = dthp->aspace_prp;

    /* act is receiver */
    if (dprp != sprp) {
        iov_t iovlist[XFER_IOV_NUM];
        int parts = 0;
        int nbytes;

        /* check dst iov addresses */
        SET_XFER_HANDLER(&xfer_dst_handlers);
        if (dprp->pid != SYSMGR_PID) {
            BOUNDARY_CHECK(dprp->boundary_addr, dst, dparts, XFER_DST_FAULT);
        }

        /* Check for a dst offset and skip over it. */
        if (doff) {
            OFFSET_SKIP(doff, dst, dparts);
        }

        do {
            XFER_PREEMPT(get_active_thread(get_cpunum()));
            SET_XFER_HANDLER(&xfer_async_handlers);

            if (sprp->pid != SYSMGR_PID) {
                BOUNDARY_CHECK(sprp->boundary_addr, src, sparts, XFER_DST_FAULT);
            }

            parts = sizeof iovlist / sizeof *iovlist;
            nbytes =
                memmgr.map_xfer(dprp, sprp, (iov_t **) & src, &sparts, (int *)&soff, iovlist, &parts,
                                sflags);
            if (nbytes <= 0) {
                if (nbytes == 0) {
                    break;
                } else {
                    XFER_FAULTRET(XFER_SRC_FAULT);
                }
            }
            sflags |= MAPADDR_FLAGS_NOTFIRST;

            if ((status = xferiov(dthp, dst, iovlist, dparts, parts, doff, soff)) != 0) {
                XFER_FAULTRET(status);
            }
            if (sparts == 0) {
                break;
            }
            doff += (unsigned)nbytes;
            OFFSET_SKIP_BR(doff, dst, dparts);

        } while (dparts);
        SET_XFER_HANDLER(0);
    } else {
        /* dprp == sprp */

        /* check dst iov addresses */
        if (dprp->pid != SYSMGR_PID) {
            SET_XFER_HANDLER(&xfer_dst_handlers);
            BOUNDARY_CHECK(dprp->boundary_addr, dst, dparts, XFER_DST_FAULT);
        }

        /* Check for a dst offset and skip over it. */
        if (doff) {
            SET_XFER_HANDLER(&xfer_dst_handlers);
            OFFSET_SKIP(doff, dst, dparts);
        }

        if (sprp->pid != SYSMGR_PID) {
            SET_XFER_HANDLER(&xfer_src_handlers);
            BOUNDARY_CHECK(sprp->boundary_addr, src, sparts, XFER_DST_FAULT);
        }

        /* Check for a dst offset and skip over it. */
        if (soff) {
            SET_XFER_HANDLER(&xfer_src_handlers);
            OFFSET_SKIP(soff, src, sparts);
        }

        /* xfer */
        SET_XFER_HANDLER(&xfer_async_handlers);
        status = xferiov(dthp, dst, src, dparts, sparts, doff, soff);
        SET_XFER_HANDLER(0);
    }

    return EOK;
}
