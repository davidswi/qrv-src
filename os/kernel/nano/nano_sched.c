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

#ifndef NDEBUG

static void rdecl ready_default(tThread * thp);

static void chk_dispatch(int chkstate)
{
    unsigned int i;
    tThread *thp;
    tThread **owner;
    tDispatch *dpp;
    tThread *act;

    if (kopt.loglevel < 3) {
        return;
    }
    /*
     * This version of chk_dispatch crashes on APS loads.
     * Some of its assertions are incorreect for aps. PR28307
     * TODO: This is a temporary patch to make debug APS loads not crash for the beta
     */
    if (ready_default != ready)
        return;

    act = get_active_thread(get_cpunum());
    if (act == NULL)
        return;     /* idle CPU — no active thread to validate */
    if (act->process == NULL)
        crash();
    dpp = act->dpp;
    if (dpp == NULL)
        crash();
    if (chkstate && act->state != STATE_RUNNING)
        crash();
    if (!DISPATCH_ISSET(dpp, 0) || (DISPATCH_THP(dpp, 0) == NULL)) {
        i = 0;
        for (;;) {
            if (i >= num_processors) {
                // If all the idles are initialized (have set prio==0),
                // and the active thread isn't an idle, we should have
                // something on the prio==0 ready list.
                if (act->priority == 0)
                    break;
                crash();
            }
            thp = procnto_prp->threads.vector[i];
            if (thp->priority != 0)
                break;
            ++i;
        }
    }
    for (i = 0; i < NUM_PRI; ++i) {
        if (DISPATCH_ISSET(dpp, i)) {
            owner = (tThread **) & DISPATCH_LST(dpp, i).head;
            if (*owner == NULL) {
                crash();
            }

            for (;;) {
                thp = *owner;
                if (thp == NULL)
                    break;
                if (!thp->process) {
                    crash();
                }
                if (thp->priority != i) {
                    crash();
                }
                if (thp->state != STATE_READY && (chkstate || thp != act)) {
                    crash();
                }
                if (TYPE_MASK(thp->type) != TYPE_THREAD) {
                    crash();
                }
                if (thp->prev.thread != owner) {
                    crash();
                }
                owner = &thp->next.thread;
            }
        } else {
            if (DISPATCH_THP(dpp, i) != NULL) {
                crash();
            }
        }
    }
}

#else

#define chk_dispatch(chkstate)

#endif

#define chk_lock() 		CRASHCHECK((get_inkernel() & (INKERNEL_NOW | INKERNEL_LOCK)) == INKERNEL_NOW)
#define chk_thread(thp)		CRASHCHECK(TYPE_MASK((thp)->type) != TYPE_THREAD)

static void rdecl mark_running_default(tThread * new);

#if CONFIG_PROCESSORS_MAX > 1        /* PDB condition is true */

#define VALIDATE_NEEDTORUN(thp) \
		if (need_to_run && (need_to_run_cpu == get_cpunum() || need_to_run == thp)) { \
			need_to_run = NULL; \
		}

static int rdecl select_cpu(tThread * thp)
{
    tThread *act;
    unsigned i, j = 0;
    int cpu = -1;
    unsigned minprio;
    unsigned alternates[PROCESSORS_MAX];

    {
    extern unsigned hart_ids[];
    for (int _hi = (int)num_processors - 1, _init = 1; _hi >= 0; --_hi) {
        i = hart_ids[_hi];
        if (_init) { j = 0; cpu = -1; minprio = thp->priority; _init = 0; }
        if (!smp_dispatch_enabled && i != get_cpunum())
            continue;
        if ((thp->runmask & (1 << i)) == 0) {
            act = get_active_thread(i);
            if (!act)
                continue;   /* CPU not yet running a thread */
            if (act->priority < minprio) {
                j = 0;
                cpu = (int)i;
                minprio = act->priority;
            } else if (act->priority == minprio) {
                alternates[j++] = i;
            }
        }
    }
    }

    // If we found a cpu make sure it is the best one in the case of
    // multiple choices!
    if (cpu != -1 && thp->runcpu != (unsigned)cpu && j) {
        while (j) {
            unsigned new_cpu;

            new_cpu = alternates[--j];
            if (new_cpu == thp->runcpu) {
                cpu = (int)new_cpu;
            }
        }
    }

    return cpu;
}

/**
 * Select_thread function for SMP.
 * Given act, cpu and prio, returns a thread pointer if a candidate equal
 * or better to act can be found (if act is non-NULL).
 *
 * Note that act, if non-NULL, is assumed to be RUNNING and will not be taken
 * off any queue.
 */
static tThread *rdecl select_thread_default(tThread * act, int cpu, int prio)
{
    tThread *thp;
    uint32_t runmask;
    int hipri;
    // act may be NULL so we get the dpp from actives
    tDispatch *dpp = get_active_thread(get_cpunum())->dpp;

    // Get pointer to highest priority queue.
    hipri = DISPATCH_HIGHEST_PRI(dpp);

    runmask = 1 << cpu;

    for (; hipri >= prio && hipri > -1; hipri--) {
        // Run down this priority queue looking for a thread which will
        // run on this processor.

        for (thp = DISPATCH_THP(dpp, hipri); thp; thp = thp->next.thread) {
            if ((thp->runmask & runmask) == 0) {
                if ((int) (unsigned) thp->priority >= prio) {

                    LINK3_REM(DISPATCH_LST(dpp, thp->priority), thp, tThread);

                    // If it was alone on this ready queue clear the readybit.
                    if (DISPATCH_THP(dpp, thp->priority) == NULL) {
                        DISPATCH_CLR(dpp, thp);
                    }
                }

                return thp;
            }
        }
    }

    return NULL;
}

#define	FIND_HIGHEST(act)	\
	(act) = select_thread(NULL, (int)get_cpunum(), -1); \
	if (act) (act)->runcpu = get_cpunum()

/* wait for clock handler to finish with the thread */
#define WAIT_FOR_CLOCK_DONE(thp)	\
		while(ticker_preamble || (thp)->ticker_using) __cpu_membarrier();

#else                           // uniprocessor
#define VALIDATE_NEEDTORUN(thp)

#define FIND_HIGHEST(act) ((act) = select_thread(NULL, 0, -1))

/**
 * Select_thread function for UP.
 * Given act and prio, returns a thread pointer if a candidate equal
 * or better to act can be found (if act is non-NULL).
 * cpu is ignored in the case of single-cpu.
 *
 * Note that act, if non-NULL, is assumed to be RUNNING and will not be taken
 * off any queue.
 */
static tThread *rdecl select_thread_default(tThread * act, int cpu, int prio)
{
    tThread *thp;
    // act may be NULL so we get the dpp from actives
    tDispatch *dpp = get_active_thread(get_cpunum())->dpp;
    int hipri;

    hipri = DISPATCH_HIGHEST_PRI(dpp);
    if (hipri < prio)
        return NULL;

    thp = DISPATCH_THP(dpp, hipri);
    if (thp == NULL) {
        // May occur if there is nothing, not even idle
        return NULL;
    }

    LINK3_REM(DISPATCH_LST(dpp, (thp)->priority), (thp), tThread);

    /* If that list is now empty, clear the readybit.   */
    if (DISPATCH_THP(dpp, (thp)->priority) == NULL) {
        DISPATCH_CLR(dpp, (thp));
    }

    return thp;
}

/* wait for clock handler to finish with thread - nothing to do for uni */
#define WAIT_FOR_CLOCK_DONE(thp)

#endif

/**
 * Mark a thread as the one being in execution on this CPU
 */
static void rdecl mark_running_default(tThread * new)
{
    tThread *old;

    old = get_active_thread(get_cpunum());
    if (!new->process) {
        kprintf("FATAL: mark_running cpu=%u new=%p tid=%d process=NULL type=%u state=%u\n",
                get_cpunum(), (void *)new, new->tid, new->type, new->state);
        crash();
    }
    set_active_thread(get_cpunum(), new);

    new->state = STATE_RUNNING;
    new->runcpu = get_cpunum();

    _TRACE_TH_EMIT_STATE(new, RUNNING);

    VALIDATE_NEEDTORUN(new)
        WAIT_FOR_CLOCK_DONE(old);

    //We didn't account for any time to the previously running
    //thread. Up the running time by a bit so that watchdog programs
    //see that this thread/process is getting a chance to run.
    //We can be smarter in the future about the value that we add.
    //RUSH3: This actually a bug - we need to do this for any scheduling
    //RUSH3: algorithm, not just round robin
    if (kerop_microaccount_hook != NULL) {
        kerop_microaccount_hook(old, new);
    } else {
        if (IS_SCHED_RR(old) && (!old->schedinfo.rr_ticks)) {
            old->running_time += 1;
            old->process->running_time += 1;
        }
    }
}


/*** Sporadic scheduler policy functions ***/
/**
 This code is used to update the replenishment object(s) adding
 them to the list if need be.  Due to the way that execution is
 currently measured (via timer tick), it is possible to call into
 this function with no consumed execution.  Since we want to do
 the replenishment bookkeeping here, simulate a small amount of
 execution to ensure that we do schedule a replenishment.

 We have chosen to deviate slightly from POSIX's "by the book"
 algorithm where a replenishment is scheduled for each time that
 a thread blocks.  On a ukernel system this leads to excessive
 fragmentation of the execution budget and a lot of time bookkeeping.
 Instead we choose to schedule one replenishment and then add to
 it as long as it is pending.  Then we give back the whole amount
 later on.

 @@@ What happens when the period is already passed .. skip this?
*/
void rdecl sched_ss_update(tThread * thp, tSchedInfo * ssinfo, tSchedReplenish * ssrepl, int drop)
{
    tSchedReplenish **pssrepl;

    chk_lock();

    //We don't do replenishments in low priority mode
    if (ssinfo->org_priority != 0) {
        return;
    }

    if (ssrepl->amount == 0) {  //First replenishment in a period
        ssrepl->amount = ssinfo->consumed;
        if (ssrepl->amount == 0) {
            ssrepl->amount++;
        }
        ssrepl->repl_time = ssinfo->activation_time + ssinfo->repl_period;

        pssrepl = &ss_replenish_list;
        while (*pssrepl && (*pssrepl)->repl_time < ssrepl->repl_time) {
            pssrepl = &(*pssrepl)->next;
        }

        //Set the time before we set the head of the list
        if (pssrepl == &ss_replenish_list) {
            ss_replenish_time = ssrepl->repl_time;
        }

        ssrepl->next = *pssrepl;
        *pssrepl = ssrepl;
    } else {                    //Replenishment already scheduled
        ssrepl->amount += ssinfo->consumed;
    }

    ssinfo->repl_count++;

    CRASHCHECK(ssrepl->amount == 0);

    if (drop) {
        ssinfo->org_priority = thp->real_priority;  //Guarantee no more ss operations
        if (thp->priority <= thp->real_priority) {
            adjust_priority(thp, ssinfo->low_priority, thp->dpp, 0);    /* CHECKME */
        }
        thp->real_priority = ssinfo->low_priority;
    }
}

/**
 We run through the pending replenishment list to take care of
 business if there are any pending replenishments which need to be
 cleaned out before we actually re-schedule.  This function returns
 0 if we have not made any adjustments to the priority.
*/
int rdecl sched_ss_adjust()
{
    int adjusted = 0;

    chk_lock();

    if (ss_replenish_list) {
        uint64_t bound;
        tThread *thp;
        tSchedReplenish *ssrepl, **pssrepl;

        snap_time(&bound, 0);

        pssrepl = &ss_replenish_list;
        while ((ssrepl = *pssrepl) && (*pssrepl)->repl_time <= bound) {
            CRASHCHECK(ssrepl->thp == NULL);
            CRASHCHECK(ssrepl->thp->policy != SCHED_SPORADIC);
            CRASHCHECK(ssrepl->thp->schedinfo.ss_info == NULL);
            //Set the time before me move the head
            if (ssrepl->next) {
                ss_replenish_time = ssrepl->next->repl_time;
            }

            //Remove this item from the replenishment list
            *pssrepl = ssrepl->next;

            if ((thp = ssrepl->thp) && IS_SCHED_SS(thp)) {
                tSchedInfo *ssinfo = thp->schedinfo.ss_info;

                //Since we gather all replenishments together, always
                //give back the entire budget.  This will change if we
                //do proper, per block, replenishment scheduling.
                ssinfo->curr_budget = ssinfo->init_budget;

                //Give back all of the replenishments
                ssinfo->repl_count = 0;

                //If the priority has been reduced, boost back to original
                if (ssinfo->org_priority != 0) {
                    ssinfo->activation_time = bound;
                    ssinfo->consumed = 0;

                    if (thp->priority <= ssinfo->org_priority) {
                        adjust_priority(thp, ssinfo->org_priority, thp->dpp, 0);    /* CHECKME */
                    }
                    thp->real_priority = ssinfo->org_priority;

                    ssinfo->org_priority = 0;

                    adjusted++;
                }

                //Clear the "first replenishment" indicator
                ssrepl->amount = ssrepl->repl_time = 0;
            }
#ifndef NDEBUG
            else {
                crash();
            }
#endif
        }
    }

    chk_dispatch(1);
    return adjusted;
}

/**
 This function will go through and clean-up after all of the
 SCHED_SPORADIC pieces which might be floating around the system.
*/
void rdecl sched_ss_cleanup(tThread * thp)
{
    tSchedReplenish **pssrepl, *ssrepl;
    tSchedInfo *ssinfo = thp->schedinfo.ss_info;
#ifndef NDEBUG
    int found = 0;
#endif

    chk_lock();
    // We're getting rid of the sporadic scheduling structure, so we have
    // switch to a policy that doesn't need it or else the clock interrupt
    // might look at some data that isn't there anymore.
    // This function gets called from two places: thread_destroy() so the
    // policy doesn't matter anymore, or sched_thread() which is going
    // to whack in an updated policy very shortly.
    thp->policy = SCHED_FIFO;

    WAIT_FOR_CLOCK_DONE(thp);

    pssrepl = &ss_replenish_list;
    while ((ssrepl = *pssrepl)) {
        if (ssrepl->thp == thp) {
            if (pssrepl == &ss_replenish_list && ssrepl->next) {
                ss_replenish_time = ssrepl->next->repl_time;
            }
            *pssrepl = ssrepl->next;
            //Only one replenishment per thread
#ifndef NDEBUG
            found++;
#else
            break;
#endif
        } else {
            pssrepl = &ssrepl->next;
        }
    }

    CRASHCHECK(found > 1);
    CRASHCHECK(ssinfo->replenishment.amount != 0 && found == 0);

    thp->schedinfo.ss_info = NULL;
    object_free(thp->process, &ssinfo_souls, ssinfo);
}

/**
 This function is called when this thread transitions from RUNNING to
 something else (presumably blocking!) so that we can cause a replenishment
 operation to happen.

 This assumes that the state of the thread which was running has already
 been set.  If the state is READY then we have been pre-empted and nothing
 has to occur.
*/
void rdecl sched_ss_block(tThread * thp, int preempted)
{

    CRASHCHECK(thp->policy != SCHED_SPORADIC);
    if (thp->schedinfo.ss_info->org_priority != 0) {
        return;
    }

    /* TODO: Do the execution snapshot here and check for expiry */
    /* Only run this code if we are being blocked (not pre-empted) */
    if (preempted) {
        return;
    }


    //This will increment the replenishment count.  The rule is that we stay high
    //if we are strictly lower than the replenishment count.  This accounts for the +1
    sched_ss_update(thp,
                    thp->schedinfo.ss_info,
                    &thp->schedinfo.ss_info->replenishment,
                    ((thp->schedinfo.ss_info->repl_count + 1) >= thp->schedinfo.ss_info->max_repl));
}

/**
 This function is called when we put a thread at the tail of the READY
 queue and we need to reset the activation time and clear the amount of
 execution time it has used.

 This assumes that the state of the thread is _going_ to be set to READY
 and that if the thread is being boosted that it has already cleared the
 dropped flag.
*/
void rdecl sched_ss_queue(tThread * thp)
{
    CRASHCHECK(thp->policy != SCHED_SPORADIC);
    if (thp->schedinfo.ss_info->org_priority != 0) {
        return;
    }

    switch (thp->state) {
    case STATE_RUNNING:        //Time already snapped for these guys
    case STATE_READY:
        break;

    default:
        snap_time(&thp->schedinfo.ss_info->activation_time, 0);
        thp->schedinfo.ss_info->consumed = 0;
        break;
    }
}

/*** End of Sporadic scheduler attributes ***/

/**
 This function is called from thread_specret() and ker_sched_set()
*/
int rdecl sched_thread(tThread * thp, int policy, struct sched_param *param)
{
    unsigned new_prio;
    tDispatch *dpp;
    int verify;
    struct _ss_schedinfo *ss_info;

    chk_lock();

    switch (policy) {
    case SCHED_ADJTOHEAD:
    case SCHED_ADJTOTAIL:
        //Just a positional change, not a parameter change.
        dpp = thp->dpp;

        if (thp->state != STATE_READY) {
            return EINVAL;
        }

        LINK3_REM(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        if (policy == SCHED_ADJTOHEAD) {
            LINK3_BEG(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        } else {
            RR_RESET_TICK(thp);
            LINK3_END(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        }

        return EOK;
    case SCHED_NOCHANGE:
        policy = thp->policy;
        break;
    case SCHED_SETPRIO:
        if (param->sched_priority <= 0 || param->sched_priority >= NUM_PRI) {
            return EINVAL;
        } else {
            new_prio = (unsigned)param->sched_priority;
        }
        if (thp->process->cred->info.euid != 0 && new_prio >= kopt.priv_prio) {
            return EPERM;
        }
        if (new_prio != thp->priority) {
            int lowered = (new_prio < thp->priority);

            adjust_priority(thp, new_prio, thp->dpp, 0);

            // If we lowered priority, ensure we will be head of priority list
            if (lowered && thp->state == STATE_READY) {
                LINK3_REM(DISPATCH_LST(thp->dpp, thp->priority), thp, tThread);
                LINK3_BEG(DISPATCH_LST(thp->dpp, thp->priority), thp, tThread);
            }
        }
        if (thp->policy == SCHED_SPORADIC && thp->schedinfo.ss_info->org_priority != 0) {
            thp->schedinfo.ss_info->org_priority = (uint8_t)new_prio;
        }
        thp->real_priority = (uint8_t)new_prio;
        return EOK;
    default:
        break;
    }
    new_prio = (unsigned)param->sched_priority;

    // Verify the policy and priority (and sporadic params) are valid
    if ((verify = kerschedok(thp, policy, param)) != EOK) {
        return verify;
    }

    /*
       If we are sporadic server, then we need to do some work.  We might already have
       a data structure, in which case we may already be active.  If we were active, then
       we only put the changes in place and expect that others will pick then up over time.
     */
    if (policy == SCHED_SPORADIC) {
        /*
           Sporatic was specified, and we're not running sporadic .. need ss_info alloced

           AM Note: Orignally, was a check against !thp->schedinfo.ss_info, and if zero, alloc.
           not really valid, as it could be non-zero, since the thread is scheduled to
           run as the inherited policy of the parent, just until we actually force a new
           policy, thus making rr_ticks increment.  Since it's a union, this would result
           in a false positive

           So the check should be WAAA state, and that the thread policy isn't SPORADIC
           initially, since we would have allocated the structure at creation time already
         */
        if (thp->policy != SCHED_SPORADIC) {
            ss_info = object_alloc(thp->process, &ssinfo_souls);
            if (ss_info == NULL) {
                return EAGAIN;
            }
            /*
               Fake an atomic operation - I need to change the schedinfo union,
               and if it's policy is RR/OTHER, potentially it will get changed
               behind our back, and corrupt who ever was using the union. The
               policy will change to whatever the thread is destined to be
               farther down.

               policy == FIFO makes no use of scheduling info, so it ensures
               that the tick won't cause corruption.
             */
            thp->policy = SCHED_FIFO;

            WAIT_FOR_CLOCK_DONE(thp);

            memset(ss_info, 0, sizeof(*thp->schedinfo.ss_info));
            ss_info->replenishment.thp = thp;
            thp->schedinfo.ss_info = ss_info;
        }

        //Thread creation and newcomers to the policy need this info snapped
        if (thp->flags & QRV_FLG_THR_WAAA || thp->policy != SCHED_SPORADIC) {
            snap_time(&thp->schedinfo.ss_info->activation_time, 0);
            thp->schedinfo.ss_info->curr_budget = timespec2nsec(&param->ss_init_budget);
        }

        //If there is a change in the attributes, we must make the change and let the
        //ramifications flow through to the other components that deal with the SS alg.
        if (thp->schedinfo.ss_info->low_priority == param->ss_low_priority &&
            thp->schedinfo.ss_info->max_repl == param->ss_max_repl &&
            thp->schedinfo.ss_info->repl_period == timespec2nsec(&param->ss_repl_period) &&
            thp->schedinfo.ss_info->init_budget == timespec2nsec(&param->ss_init_budget)) {
            //No change, don't do anything
        } else {
            thp->schedinfo.ss_info->low_priority = (uint8_t)param->ss_low_priority;
            thp->schedinfo.ss_info->max_repl = (uint16_t)param->ss_max_repl;
            thp->schedinfo.ss_info->repl_period = timespec2nsec(&param->ss_repl_period);
            thp->schedinfo.ss_info->init_budget = timespec2nsec(&param->ss_init_budget);

            //If dropped, then adjust to the low priority, save hi priority
            if (thp->schedinfo.ss_info->org_priority != 0) {
                thp->schedinfo.ss_info->org_priority = (uint8_t)new_prio;
                new_prio = (unsigned)param->ss_low_priority;
            }
        }
    } else {
        if (thp->policy == SCHED_SPORADIC) {
            thp->policy = SCHED_FIFO;   //Temporary since we are nuking SS structures
            sched_ss_cleanup(thp);
        }
        RR_RESET_TICK(thp);
    }

    // Change policy and priority after fiddling with attributes
    thp->policy = (uint8_t)policy;

    adjust_priority(thp, new_prio, thp->dpp, 0);
    thp->real_priority = (uint8_t)new_prio;

    return EOK;
}

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
/** send an ipi to notify that a blocked thread doing msg xfer is force_readied */
static void force_ready_msgxfer(tThread * thp, unsigned err)
{
    int i;

    SETKSTATUS(thp, -err);
    thp->internal_flags |= QRV_ITF_MSG_FORCE_RDY;

/* only in a CPU which is not doing msg xfer could force_ready a thread
which is blocked and doing msg xfer */
/* search actives[] to see who is doing the msgxfer, and send ipi to preempt that one */
    {
        extern unsigned hart_ids[];
        for (int _hi = 0; _hi < num_processors; _hi++) {
            unsigned h = hart_ids[_hi];
            if (!get_active_thread(h))
                continue;
            if (get_active_thread(h)->internal_flags & QRV_ITF_MSG_DELIVERY) {
                if (((tThread *) get_active_thread(h)->blocked_on) == thp) {
                    SENDIPI(h, IPI_RESCHED);
                    break;
                }
            }
        }
    }
}
#endif

/**
 Resettle the priorities of synchronization object owners after one of the elements
 in the chain has adjusted its prioirity (down).  The first pass is used really to determine
 what kind of synchronization object is being worked on (using the state as an overload)
 and the second pass uses the state of the owner of that synchronization object to
 determine if there is a chain to follow or not.
*/
static void rdecl priority_chain_drop(tThread * thp, int why)
{
    tSync *syp;
    tThread *next_owner;
    unsigned restore_priority;

    do {
        //Synchronizaion object switch
        switch (why) {
        case STATE_MUTEX:{
                restore_priority = thp->real_priority;
                if ((syp = thp->mutex_holdlist) && (next_owner = pril_first(&syp->waiting))) {
                    if (restore_priority < next_owner->priority) {
                        restore_priority = next_owner->priority;
                    }
                }
                if (thp->priority > restore_priority) {
                    adjust_priority(thp, restore_priority, thp->dpp, 1);
                } else {
                    thp = NULL;
                }
                break;
            }

        case STATE_REPLY:
        case STATE_SEND:
            //TODO: Chain through the resmgr
        default:
            thp = NULL;
        }

        //No change is expected
        if (thp == NULL) {
            break;
        }

        //Synchronization object owner switch
        switch (thp->state) {
        case STATE_MUTEX:{
                tProcess *prp;
                int id;
                unsigned long owner;

                //If we are not at the head of the list, then we aren't affecting anything
                syp = thp->blocked_on;
                if (pril_first(&syp->waiting) != thp) {
                    thp = NULL;
                    break;
                }

                //Find the owner of the mutex we are blocked on and move to it
                owner = thp->args.mu.owner;
                id = SYNC_PINDEX(owner);
                if (id && id < process_vector.nentries && VECP(prp, &process_vector, id)) {
                    thp = vector_lookup(&prp->threads, SYNC_TID(owner));
                    why = STATE_MUTEX;
                } else {
                    thp = NULL;
                }
                break;
            }

        case STATE_SEND:
        case STATE_REPLY:
            //TODO: Chain through the resmgr
        default:
            thp = NULL;
        }


    } while (thp != NULL);
}

int rdecl force_ready(tThread * thp, unsigned err)
{

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
#ifndef NDEBUG
    if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
        //kprintf("try to force_ready() state %x.\n",thp->state);
    }
#endif
#endif

    chk_lock();
    CRASHCHECK((TYPE_MASK(thp->type) != TYPE_THREAD) && (TYPE_MASK(thp->type) != TYPE_VTHREAD));

    // Make sure short message flag is cleared
    if (thp->state != STATE_READY && thp->state != STATE_RUNNING && thp->state != STATE_REPLY) {
        thp->flags &= ~QRV_FLG_THR_BUFF_MSG;
    }

    switch (thp->state) {
    case STATE_READY:
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
        if (thp->internal_flags & QRV_ITF_MSG_FORCE_RDY) {
            /* this means that the chanel has been destroyed, put the thread in ready queue */
            if (TYPE_MASK(thp->type) == TYPE_VTHREAD) {
                thp->state = STATE_STOPPED;
                snap_time(&thp->timestamp_last_block, 0);
                if (thp->flags & QRV_FLG_THR_KILLSELF) {
                    object_free(NULL, &vthread_souls, thp);
                }
            } else {
                ready(thp);
            }
        }
#endif
        //fall through
    case STATE_RUNNING:
        thp->restart = NULL;    // Abort any restart on a message pass
        /* Fall Through */

    case STATE_DEAD:
    case STATE_STOPPED:
        return 1;
    case STATE_WAITPAGE:
    case STATE_STACK:
        return 0;

    case STATE_NET_REPLY:
    case STATE_REPLY:{
            tConnect *cop = thp->blocked_on;
            tChannel *chp;

            if ((TYPE_MASK(thp->type) != TYPE_VTHREAD) && (cop->flags & COF_NETCON)) {
                chp = net.chp;
            } else {
                chp = cop->channel;
            }

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
                force_ready_msgxfer(thp, err);
#ifndef NDEBUG
                //kprintf("try to ready STATE_REPLY.\n");
#endif
                return 0;
            }
#endif
            //
            // If the channel wants an unblock pulse and the responsible
            // process _isn't_ dying, we can't unblock this thread just
            // yet.
            //
            if (chp && (chp->flags & QRV_FLG_CHF_UNBLOCK)
                && !(err & _FORCE_NO_UNBLOCK)
                && ((chp->process == NULL)
                    || !(chp->process->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_DESTROYALL)))
                && (thp->state == STATE_REPLY)) {
                int rcvid;
                if (TYPE_MASK(thp->type) == TYPE_VTHREAD) {
                    rcvid = (int)((((tVthread *) thp)->un.net.vtid << 16) | cop->scoid);
                } else if (cop->flags & COF_NETCON) {
                    rcvid = (int)((thp->args.ms.coid << 16) | 0xffff);
                } else {
                    rcvid = (int)((thp->tid << 16) | cop->scoid);
                }
                _TRACE_COMM_EMIT_SPULSE_UN(cop, cop->scoid | QRV_SIDE_CHANNEL, thp->priority);
                if (!(thp->internal_flags & QRV_ITF_UNBLOCK_QUEUED)) {
                    unsigned flags;

                    flags = pulse_souls.flags;
                    pulse_souls.flags |= SOUL_CRITICAL; /* unblock pulse can be considered critical */
                    if (pulse_deliver(chp, thp->priority, _PULSE_CODE_UNBLOCK,
                                      (uintptr_t)rcvid, cop->scoid | QRV_SIDE_CHANNEL, 0) != EOK) {
                        /*
                         * If there was a server fault and the pulse could not
                         * be delivered, let the client unblock as if the server
                         * handled the pulse.
                         */
                        err |= _FORCE_SET_ERROR;
                    } else {
                        thp->internal_flags |= QRV_ITF_UNBLOCK_QUEUED;
                    }
                    pulse_souls.flags = (uint8_t)flags;  /* restore pulse_soul flags */
                }
                if (err & _FORCE_KILL_SELF) {
                    thp->flags |= QRV_FLG_THR_KILLSELF | QRV_FLG_THR_ONLYME;
                }
                if ((err & _FORCE_SET_ERROR) == 0) {
                    thp->flags |= QRV_FLG_THR_UNBLOCK_REQ;
                    return 0;
                }
                thp->flags &= ~QRV_FLG_THR_UNBLOCK_REQ;
            }
            if (thp->args.ms.server != NULL) {
                if (thp->args.ms.server->client == NULL) {
                    crash();
                }
                thp->args.ms.server->client = NULL;
                thp->args.ms.server = NULL;
            }
            if (thp->restart) {
                if ((thp->restart->flags & (QRV_FLG_THR_RCVINFO | QRV_FLG_THR_SHORT_MSG)) != 0) {
                    KERCALL_RESTART(thp->restart);
                    thp->restart->flags &= ~(QRV_FLG_THR_RCVINFO | QRV_FLG_THR_SHORT_MSG);
                    thp->internal_flags &= ~QRV_ITF_SPECRET_PENDING;
                    thp->restart = NULL;
                }
            }

            if (cop->links == 0) {
                crash();
            } else if (--cop->links == 0) {
                connect_detach(cop, thp->priority);
            }
        }

        /* Fall Through */

    case STATE_RECEIVE:
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
        if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
            force_ready_msgxfer(thp, err);
#ifndef NDEBUG
            //kprintf("try to ready STATE_RECEIVE.\n");
#endif
            return 0;
        }
#endif
        thp->internal_flags &= ~QRV_ITF_RCVPULSE;
        thp->restart = NULL;    // Abort any restart on a message pass
        LINKPRIL_REM(thp);
        break;

    case STATE_NET_SEND:
    case STATE_SEND:{
            tConnect *cop = thp->blocked_on;

#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (thp->internal_flags & QRV_ITF_MSG_DELIVERY) {
                force_ready_msgxfer(thp, err);
#ifndef NDEBUG
                //kprintf("try to ready STATE_SEND.\n");
#endif
                return 0;
            }
#endif
            pril_rem(&cop->channel->send_queue, thp);

            if (cop->links == 0) {
                crash();
            } else if (--cop->links == 0) {
                connect_detach(cop, thp->priority);
            }
            break;
        }

    case STATE_MUTEX:
        {
            tThread *thp2;
            tProcess *prp;
            tSync *syp;
            int id;
            unsigned long owner;

            CRASHCHECK(TYPE_MASK(thp->type) != TYPE_THREAD);
            syp = thp->blocked_on;
            if (pril_first(&syp->waiting) == thp) {
                tThread *first;

                //Remove the thread from the mutex list
                owner = thp->args.mu.owner;
                if (owner != 0) {
                    mutex_holdlist_rem(syp);
                }
                pril_rem(&syp->waiting, thp);

                //Identify the owner of the mutex, could be null if orphaned
                thp2 = NULL;
                id = SYNC_PINDEX(owner);
                if (id && id < process_vector.nentries && VECP(prp, &process_vector, id)) {
                    thp2 = vector_lookup(&prp->threads, SYNC_TID(owner));
                }

                first = pril_first(&syp->waiting);
                if (first && TYPE_MASK(first->type) == TYPE_THREAD) {
                    if (thp2) {
                        mutex_holdlist_add(thp2, syp);
                    } else {
                        owner = 0;
                    }
                    first->args.mu.owner = owner;
                }

                //Re-adjust the boosted mutex owner if required
                if (thp2 && (thp != thp2) && (thp->priority == thp2->priority)
                    && (thp2->priority > thp2->real_priority)) {
                    priority_chain_drop(thp2, STATE_MUTEX);
                }

                break;
            }
        }
        /* Fall Through */
    case STATE_CONDVAR:
    case STATE_SEM:
        pril_rem(&((tSync *) thp->blocked_on)->waiting, thp);
        break;

    case STATE_WAITTHREAD:
        ((tThread *) thp->blocked_on)->flags |= (QRV_FLG_THR_KILLSELF | QRV_FLG_THR_ONLYME);
        /* Fall Through */

    case STATE_JOIN:
        ((tThread *) thp->blocked_on)->join = NULL;
        break;

    case STATE_SIGSUSPEND:
    case STATE_SIGWAITINFO:
    case STATE_NANOSLEEP:
    case STATE_INTR:
        break;

    default:
        crash();
    }

    if (thp->state != STATE_READY && thp->state != STATE_RUNNING) {
        kererr(thp, (int)(err & ~_FORCE_BITS));
        if (TYPE_MASK(thp->type) == TYPE_VTHREAD) {
            CRASHCHECK(thp->state != STATE_SEND && thp->state != STATE_REPLY);
            thp->state = STATE_STOPPED;
            snap_time(&thp->timestamp_last_block, 0);

            _TRACE_TH_EMIT_STATE(thp, STOPPED);
            if (thp->flags & QRV_FLG_THR_KILLSELF) {
                CRASHCHECK(vector_lookup(&vthread_vector, thp->un.net.vtid));
                object_free(NULL, &vthread_souls, thp);
            }
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
            if (!(thp->internal_flags & QRV_ITF_NET_UNBLOCK) && net.chp) {
                /* send a pulse to qnet to let the client thread go */
                _TRACE_COMM_EMIT_SPULSE_QUN((-1), thp->priority);
                pulse_deliver(net.chp, thp->priority, _PULSE_CODE_NET_UNBLOCK, thp->un.net.vtid, -1,
                              0);
            }
#endif
        } else {
            ready(thp);
        }
    }

    return 1;
}


/**
 * Block the active thread and scan down the ready queue looking for
 * thread of next highest priority.
 * Assume that active must have been the thread of highest priority
 * or it would not have been running. At least one thread is always
 * ready (the idle thread).
 *
 * Note that this function is called quite a bit, but we
 * don't create a special version for the non-standard scheduler.
 * Instead, the FIND_HIGHEST() macro is used to indirect to the
 * alternate scheduler functions if needed.
 */

void rdecl block(void)
{
    tThread *act = get_active_thread(get_cpunum()), *thp = act;

    chk_lock();
    chk_dispatch(0);

    snap_time(&(act->timestamp_last_block), 0);

    // Check for timeout timer
    if (act->timeout_flags & QRV_FLG_TIMEOUT_MASK) {
        timeout_start(act);
    }

    // Get highest priority thread which can run on this processor.
    FIND_HIGHEST(act);

    if (!act) {
        /*
         * No runnable thread on this CPU's dispatch queue.
         * Clear actives[cpu] so __kercall detects the mismatch
         * and calls cpu_save_and_exit → __ker_exit → cpu_idle.
         */
        unsigned cpu = get_cpunum();
        set_active_thread(cpu, NULL);
        return;
    }

    if (IS_SCHED_RR(thp)) {
        if ((thp == act) || (thp->priority < act->priority)) {
            /* preempt */
            RR_ADD_PREEMPT_TICK(thp);
        }
    }

    mark_running(act);

    switch (thp->state) {
    case STATE_STOPPED:
    case STATE_WAITPAGE:
    case STATE_STACK:
        break;
    default:
        thp->blocked_on = NULL;
    }

    // Mark execution and schedule a replenishment if needed
    if (thp != act) {
        SS_STOP_RUNNING(thp, (thp->priority < act->priority));
    }

    chk_dispatch(1);
}


/**
//
//	Make a thread ready to run. If the priority of this thread
//	is higher than active, then make this one active. Ready asumes
//	that if this is true, then it must now be the only thread
//	of that priority which is ready to run, so no searching
//	through the dispatch is necessary.
//*/

static void rdecl ready_default(tThread * thp)
{
    tThread *act;
    tDispatch *dpp;
    uint8_t prio = thp->priority;
    int was_sendvnc = 0;

    chk_lock();
    chk_dispatch(1);
    chk_thread(thp);
    CRASHCHECK(thp == get_active_thread(get_cpunum()));
    CRASHCHECK(thp->state == STATE_RUNNING);
    CRASHCHECK(thp->state == STATE_READY);

    if (thp->timeout_flags)
        timeout_stop(thp);

    if (thp->state == STATE_REPLY && _TRACE_GETSYSCALL(thp->syscall) == __KER_MSG_SENDVNC) {
        was_sendvnc = 1;
    }

    // Make sure the thread does not have a pending stop
    if ((thp->flags & QRV_FLG_THR_TO_BE_STOPPED) && !(thp->flags & QRV_FLG_THR_KILLSELF)) {
        thp->state = STATE_STOPPED;
        snap_time(&thp->timestamp_last_block, 0);
        _TRACE_TH_EMIT_STATE(thp, STOPPED);
        chk_dispatch(1);
        return;
    }

    thp->next.thread = NULL;
    thp->prev.thread = NULL;

#if CONFIG_PROCESSORS_MAX <= 1
    SS_CHECK_EXPIRY(get_active_thread(get_cpunum()));
#endif

    // If new thread is higher priority we make it active
    act = get_active_thread(get_cpunum());
    if (act == NULL) {
        /*
         * No active thread on this CPU (called from cpu_idle's
         * intrevent_drain path).  Enqueue as READY.
         *
         * This CPU's idle_pick_thread will check the queue next,
         * but the thread's runmask may prevent it from running here.
         * Wake all other idle CPUs so one of them can pick it up.
         */
        thp->state = STATE_READY;
        _TRACE_TH_EMIT_STATE(thp, READY);
        dpp = thp->dpp;
        LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
        DISPATCH_SET(dpp, thp);
#if CONFIG_PROCESSORS_MAX > 1
        {
            unsigned mycpu = get_cpunum();
            for (unsigned i = 0; i < num_processors; i++) {
                if (i != mycpu && get_active_thread(i) == NULL)
                    SENDIPI(i, IPI_RESCHED);
            }
        }
#endif
        return;
    }
    dpp = act->dpp;

#if CONFIG_PROCESSORS_MAX > 1
    {
        int cpu;

        // Set the activation time, clear the consumed
        SS_MARK_ACTIVATION(thp);

        if (STATE_LAZY_RESCHED(thp) && (prio <= act->priority)
            && (thp->runmask & (1 << get_cpunum())) == 0) {
            /*
             * To cut down on inter-core thrashing we try to keep client and server
             * threads on the same core.
             *
             * Typically the server will block right after making the client ready
             * and then the client will run.
             */
            thp->state = STATE_READY;
            _TRACE_TH_EMIT_STATE(thp, READY);
            if (was_sendvnc) {
                RR_ADD_PREEMPT_TICK(thp);
                LINK3_BEG(DISPATCH_LST(dpp, prio), thp, tThread);
            } else {
                RR_RESET_TICK(thp);
                LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
            }
            DISPATCH_SET(dpp, thp);
            return;
        }
        if ((cpu = select_cpu(thp)) >= 0) {
            /*
             * We have found a CPU for which this thread is the highest priority
             */

            // Do we need to assign another cpu this thread.
            if (cpu != get_cpunum()) {
                thp->state = STATE_READY;
                _TRACE_TH_EMIT_STATE(thp, READY);
                if (was_sendvnc) {
                    RR_ADD_PREEMPT_TICK(thp);
                    LINK3_BEG(DISPATCH_LST(dpp, prio), thp, tThread);
                } else {
                    RR_RESET_TICK(thp);
                    LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
                }
                DISPATCH_SET(dpp, thp);

                // Disable need_to_run for now.
#if 0
                if (need_to_run == NULL && (thp->flags & QRV_FLG_THR_SPECRET_MASK) == 0) {
                    need_to_run_cpu = cpu;
                    need_to_run = thp;
                }
#endif

                SENDIPI((unsigned)cpu, IPI_RESCHED);
                return;
            }

            // The thread can replace the thread on this processor core.
            mark_running(thp);

            thp = act;
            RR_ADD_PREEMPT_TICK(act);
            act->state = STATE_READY;
            LINK3_BEG(DISPATCH_LST(dpp, act->priority), act, tThread);

            SS_STOP_RUNNING(act, 1);
        } else {
            thp->state = STATE_READY;
            //If new thread is lower or equal prio, it goes at end of it's
            //ready queue, unless it was blocked due to a MsgSendvnc call (see
            // the above description of this issue.
            if (was_sendvnc) {
                RR_ADD_PREEMPT_TICK(thp);
                LINK3_BEG(DISPATCH_LST(dpp, prio), thp, tThread);
            } else {
                RR_RESET_TICK(thp);
                LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
            }
        }
    }
#else

    // Set the activation time, clear the consumed on ready or running
    SS_MARK_ACTIVATION(thp);

    if (prio > act->priority) {
        mark_running(thp);
        thp = act;
        //If new thread is higher prio, the old active is put at head
        //of it's ready queue (think fifo scheduling).
        RR_ADD_PREEMPT_TICK(act);
        act->state = STATE_READY;
        LINK3_BEG(DISPATCH_LST(dpp, act->priority), act, tThread);

        SS_STOP_RUNNING(act, 1);
    } else {
        thp->state = STATE_READY;
        //If new thread is lower or equal prio, it goes at end of it's
        //ready queue, unless it was blocked due to a MsgSendvnc call (see
        // the above description of this issue.
        if (was_sendvnc) {
            RR_ADD_PREEMPT_TICK(act);
            LINK3_BEG(DISPATCH_LST(dpp, prio), thp, tThread);
        } else {
            RR_RESET_TICK(thp);
            LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
        }
    }
#endif
    _TRACE_TH_EMIT_STATE(thp, READY);
    DISPATCH_SET(dpp, thp);
    chk_dispatch(1);
}


/**
//
//	Block the active thread and ready the specified thread.
//	If the new thread is of higher priority than active, then
//	it can be made active immediately. If not, we must scan
//	the dispatch looking for the highest priority ready
//	thread.
//*/

static void rdecl block_and_ready_default(tThread * thp)
{
    tThread *act = get_active_thread(get_cpunum());
    tDispatch *dpp;
    uint8_t prio;

    chk_lock();
    chk_dispatch(0);
    chk_thread(thp);

    // Check for timeout timers
    if (act->timeout_flags & QRV_FLG_TIMEOUT_MASK) {
        timeout_start(act);
    }

    if (thp->timeout_flags)
        timeout_stop(thp);

    thp->next.thread = NULL;
    thp->prev.thread = NULL;

    thp->restart = NULL;
    // If thp has a pending stop then degrade block_and_ready() to just block()
    if ((thp->flags & QRV_FLG_THR_TO_BE_STOPPED) && !(thp->flags & QRV_FLG_THR_KILLSELF)) {
        thp->state = STATE_STOPPED;
        _TRACE_TH_EMIT_STATE(thp, STOPPED);
        block();
        chk_dispatch(1);
        return;
    }
    SNAP_TIME_INLINE(act->timestamp_last_block, 0);
    dpp = thp->dpp;
    prio = thp->priority;

    //We are blocking the active thread (externally) so stop the running
    //Mark the activation time for this new thread
    SS_STOP_RUNNING(act, ((act->state == STATE_READY) || (act->state == STATE_RUNNING)));
    SS_MARK_ACTIVATION(thp);

#if CONFIG_PROCESSORS_MAX > 1
    // Should the new thread run on this cpu.
    if ((thp->runmask & (1 << get_cpunum())) == 0) {
        if (prio > act->priority || prio > DISPATCH_HIGHEST_PRI(dpp)) {
            mark_running(thp);
            chk_dispatch(1);
            return;
        }
    } else {
        int cpu;

        if ((cpu = select_cpu(thp)) >= 0) {
            // The thread should run on another processor.
            if (cpu == get_cpunum())
                crash();
            SENDIPI((unsigned)cpu, IPI_RESCHED);
        }
    }
#else
    // Will thp be the highest priority thread ready to run?
    if (prio > act->priority || prio > DISPATCH_HIGHEST_PRI(dpp)) {
        mark_running(thp);
        chk_dispatch(1);
        return;
    }
#endif

    // Add thp to ready queue.
    if (thp->policy == SCHED_FIFO) {
        // FIFO threads must be queued at the end of the list to ensure
        // we don't cause this thread to run before any other FIFO threads
        // that are runnable at this priority
        LINK3_END(DISPATCH_LST(dpp, prio), thp, tThread);
    } else {
        LINK3_BEG(DISPATCH_LST(dpp, prio), thp, tThread);
    }
    DISPATCH_SET(dpp, thp);
    thp->state = STATE_READY;

    _TRACE_TH_EMIT_STATE(thp, READY);
    FIND_HIGHEST(act);

    mark_running(act);

    chk_dispatch(1);
}


/**
 * Remove a thread from the ready list. If the thread being make
 * unready is the active thread we call block() otherwise the thread
 * being made unready is not active. As such, active must be higher
 * priority than the thread being made unready. Therefore we do not need
 * to change active.
 */
void rdecl unready(tThread * thp, int newstate)
{
    tDispatch *dpp;

    if (sync_mutex_lock_hook_for_block && (newstate == STATE_MUTEX)) {
        sync_mutex_lock_hook_for_block(thp);
    }

    chk_lock();
    chk_thread(thp);

    if (thp == get_active_thread(get_cpunum())) {
        CRASHCHECK(thp->state != STATE_RUNNING);

        thp->state = (uint8_t)newstate;

        _TRACE_TH_EMIT_ANY_STATE(thp, (unsigned) newstate);
        block();
        return;
    }

    CRASHCHECK(thp->state == STATE_RUNNING);

    // Only remove from dispatch list if READY
    if (thp->state == STATE_READY) {
        dpp = thp->dpp;
        LINK3_REM(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        if (!DISPATCH_THP(dpp, thp->priority)) {
            DISPATCH_CLR(dpp, thp);
        }
    }

    SNAP_TIME_INLINE(thp->timestamp_last_block, 0);

    thp->state = (uint8_t)newstate;
    _TRACE_TH_EMIT_ANY_STATE(thp, (unsigned) newstate);

    // Check for timeout timer
    if (thp->timeout_flags & QRV_FLG_TIMEOUT_MASK) {
        timeout_start(thp);
    }

    chk_dispatch(1);
}

/**
 * The yield call implements the SchedYield() kernel call. The global
 * rescheduling is handled through the resched() call below.
 * Since this is one of the top benchmarked microkernel calls,
 * we special-case a UP and SMP. AP has its own version.
 */


static void rdecl yield_default(void)
{
    tThread *act = get_active_thread(get_cpunum());
    tThread *thp;
    uint8_t prio = act->priority;
    tDispatch *dpp;
#if CONFIG_PROCESSORS_MAX > 1
    uint32_t runmask = 1 << get_cpunum();
#endif

    // Run down this priority queue looking for a thread which will
    // run on this processor.
    chk_lock();


    /*
     * For UP, this is really simple. If there is another thread
     * at the same pririty, just swap it for actives, else return.
     */

    dpp = act->dpp;

#if CONFIG_PROCESSORS_MAX > 1
    for (thp = DISPATCH_THP(dpp, prio); thp != NULL; thp = thp->next.thread) {
        if ((thp->runmask & runmask) == 0)
            break;
    }
#else
    thp = DISPATCH_THP(dpp, prio);
#endif

    if (thp == NULL) {
        return;
    }

    // We have a new thp, swap it in with act
    LINK3_REM(DISPATCH_LST(dpp, prio), (thp), tThread);
    LINK3_END(DISPATCH_LST(dpp, prio), act, tThread);

    RR_RESET_TICK(act);
    act->state = STATE_READY;
    _TRACE_TH_EMIT_STATE(act, READY);

    mark_running(thp);
    SS_STOP_RUNNING(act, 0);
    SS_MARK_ACTIVATION(act);

    chk_dispatch(1);

}

/**
 * This function is called on a clock tick (or from another CPU)
 * when we need to do a global scheduling operation.
 */
static void rdecl resched_default(void)
{
    tThread *act = get_active_thread(get_cpunum());
    tThread *thp;
    tDispatch *dpp = act->dpp;
    uint8_t prio = act->priority;

    // Run down this priority queue looking for a thread which will
    // run on this processor.
    chk_lock();

    //If we are coming in from an ISR where the expiry of the execution
    //budget of a SS thread was detected, then look at rescheduling and
    //potentially drop the priority of the active thread. If this is
    //done then don't bother with the rest of the yield operation
    //since actives has already been re-evaluated
    SS_CHECK_EXPIRY(act);

    // If there is a replenishment pending, then do the adjustment
    // If actives has changed above, early out.
    if ((ss_replenish_list && sched_ss_adjust() != 0) || (act != get_active_thread(get_cpunum()))) {
        return;
    }

    CRASHCHECK(get_active_thread(get_cpunum()) != act);

    // check if this process exceeded its max cpu usage
    if (act->process->running_time > act->process->max_cpu_time && !(act->flags & QRV_FLG_THR_KILLSELF)) {

        /* CPU time exceeded — kill the process directly (signals removed) */
        act->flags |= QRV_FLG_THR_KILLSELF;
        return;
    }

    // Find highest priority thread which can run on this processor.
    // Unlink from ready queue if its priority is >= than actives.
    // Note that since SCHED_FIFO threads cannot, by definition
    // be punted from the processor except by a higher priority thread,
    // we restrict the priority we can select from to those higher
    // than act's priority in that case.
    prio = (uint8_t)((act->runmask & (1 << get_cpunum())) ? 0 :
        (act->policy == SCHED_FIFO) ? min(act->priority + 1, NUM_PRI - 1) : act->priority);
    thp = select_thread(act, (int)get_cpunum(), prio);

    /*
     * If thp is non-NULL, then select_thread has found someone equal or
     * better to run, although the thread's priority may be lower than
     * what we're currently running.
     */
    if (thp) {

        RR_ADD_PREEMPT_TICK(act);

        // Add active to ready queue. If tick count >= RR_MAXTICKS, the
        // assumption is we've consummed our sched quantum. Otherwise, we've
        // been preempted and go back to the head of the queue.
        if (IS_SCHED_RR(act) && RR_GET_TICKS(act) >= RR_MAXTICKS) {
            RR_RESET_TICK(act);
            LINK3_END(DISPATCH_LST(dpp, act->priority), act, tThread);
        } else {
            // otherwise keep active at the head of the queue
            LINK3_BEG(DISPATCH_LST(dpp, act->priority), act, tThread);
        }
        DISPATCH_SET(dpp, act);

        act->state = STATE_READY;
        _TRACE_TH_EMIT_STATE(act, READY);
        mark_running(thp);
    } else {
#if CONFIG_PROCESSORS_MAX > 1
        _TRACE_TH_EMIT_STATE(act, RUNNING);
        VALIDATE_NEEDTORUN(0)
#endif
    }
    chk_dispatch(1);
}

/**
 * Adjust the priority of a thread to the new value of prio
 * This may involve changing the active thread.
 *
 * The priority_inherit parameter is used to indicate whether this adjustment is the
 * result of a priority inheritance protocol.  If so, then when dropping priority we
 * consider it a preemptation and place the thread at the begining of the ready
 * queue.  Otherwise it goes on the end of the queue and gets it's round robin
 * information reset.
 */
static void rdecl
adjust_priority_default(tThread * thp, unsigned prio, tDispatch * newdpp, int priority_inherit)
{
    tThread *act = get_active_thread(get_cpunum());
    tDispatch *dpp;

    chk_lock();
    chk_dispatch(1);
    chk_thread(thp);

    if (thp->priority == prio) {
        if (thp == act) {
            yield();
        }
        return;
    }

    dpp = thp->dpp;
    switch (thp->state) {
    case STATE_READY:
        CRASHCHECK(thp == act);
        chk_thread(thp);

        // Unlink from the ready queue
        LINK3_REM(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        if (!DISPATCH_THP(dpp, thp->priority)) {
            DISPATCH_CLR(dpp, thp);
        }

        thp->priority = (uint8_t)prio;
#if CONFIG_PROCESSORS_MAX > 1
#ifndef NDEBUG
        // pretty hokey, but ready_default() has a
        //     CRASHCHECK(thp->state == STATE_READY)
        // and we want to keep that check
        thp->state = STATE_DEAD;
#endif
        ready(thp);
#else
        if (thp->priority > act->priority) {
            act->state = STATE_READY;
            _TRACE_TH_EMIT_STATE(act, READY);
            RR_ADD_PREEMPT_TICK(act);
            mark_running(thp);
            thp = act;
            //This guy should go to the head of the priority list, not the tail
            LINK3_BEG(DISPATCH_LST(dpp, thp->priority), thp, tThread);

            SS_STOP_RUNNING(act, 1);
        } else {
            // Put lower of (act, thp) to the end of the ready queue for its priority
            RR_RESET_TICK(thp);
            LINK3_END(DISPATCH_LST(dpp, thp->priority), thp, tThread);
        }

        DISPATCH_SET(dpp, thp);
#endif
        chk_dispatch(1);
        break;

    case STATE_RUNNING:
        chk_thread(thp);
#if CONFIG_PROCESSORS_MAX > 1
        // Thread is running on another processor so kick it to adjust.
        if (act != thp) {
            thp->priority = (uint8_t)prio;
            SENDIPI(thp->runcpu, IPI_RESCHED);
            break;
        }

        // Thread is running on this processor.
        if (prio < act->priority) {
            // Did we lower our prio below another thread which can run?
            thp = select_thread(act, (int)get_cpunum(), (int)prio);
            if (thp && thp->priority >= prio) {
                // Another thread is now higher/equal priority.
                // Put active into ready queue
                act->state = STATE_READY;
                act->priority = (uint8_t)prio;
                if (priority_inherit) {
                    RR_ADD_PREEMPT_TICK(act);
                    LINK3_BEG(DISPATCH_LST(dpp, act->priority), act, tThread);
                } else {
                    RR_RESET_TICK(act);
                    LINK3_END(DISPATCH_LST(dpp, act->priority), act, tThread);
                }

                DISPATCH_SET(dpp, act);

                _TRACE_TH_EMIT_STATE(act, READY);

                mark_running(thp);

                SS_STOP_RUNNING(act, 1);
            } else {
                act->priority = (uint8_t)prio;
                _TRACE_TH_EMIT_ANY_STATE(act, act->state);
            }
        } else {
            act->priority = (uint8_t)prio;
            _TRACE_TH_EMIT_ANY_STATE(act, act->state);
        }
#else
        CRASHCHECK(thp != act);
        if (prio < act->priority && prio <= DISPATCH_HIGHEST_PRI(dpp)) {
            tThread *oldact = act;

            // Put active into ready queue
            act->priority = (uint8_t)prio;
            act->state = STATE_READY;

            _TRACE_TH_EMIT_STATE(act, READY);
            if (priority_inherit) {
                RR_ADD_PREEMPT_TICK(act);
                LINK3_BEG(DISPATCH_LST(dpp, act->priority), act, tThread);
            } else {
                RR_RESET_TICK(act);
                LINK3_END(DISPATCH_LST(dpp, act->priority), act, tThread);
            }

            DISPATCH_SET(dpp, act);

            // Get highest priority thread.
            act = DISPATCH_THP(dpp, DISPATCH_HIGHEST_PRI(dpp));
            LINK3_REM(DISPATCH_LST(dpp, act->priority), act, tThread);
            /* If that list is now empty, clear the readybit.   */
            if (DISPATCH_THP(dpp, act->priority) == NULL) {
                DISPATCH_CLR(dpp, act);
            }

            mark_running(act);

            SS_STOP_RUNNING(oldact, 1);
        } else {
            act->priority = (uint8_t)prio;
            _TRACE_TH_EMIT_ANY_STATE(act, act->state);
        }
#endif
        chk_dispatch(1);
        break;

    case STATE_NET_SEND:
    case STATE_SEND:{
            tConnect *cop = thp->blocked_on;

            if (cop != NULL) {
                // Reposition the item on the send queue to match new priority
                pril_rem(&cop->channel->send_queue, thp);
                thp->priority = (uint8_t)prio;
                pril_add(&cop->channel->send_queue, thp);
            } else {
                thp->priority = (uint8_t)prio;
            }
            break;
        }

    case STATE_CONDVAR:
    case STATE_SEM:{
            tSync *syp = thp->blocked_on;

            if (syp != NULL) {
                // Reposition the item on the waiting list to match new priority
                pril_rem(&syp->waiting, thp);
                thp->priority = (uint8_t)prio;
                pril_add(&syp->waiting, thp);
            } else {
                thp->priority = (uint8_t)prio;
            }
            break;
        }

    case STATE_MUTEX:{
            tSync *syp = thp->blocked_on;
            tThread *first;
            tProcess *prp;
            unsigned long owner;
            unsigned id;

            if (syp != NULL) {
                first = pril_first(&syp->waiting);

                owner = first->args.mu.owner;
                if (owner != 0) {
                    first->args.mu.owner = 0;
                    mutex_holdlist_rem(syp);
                }

                // Reposition the item on the waiting list to match new priority
                pril_rem(&syp->waiting, thp);
                thp->priority = (uint8_t)prio;
                pril_add(&syp->waiting, thp);

                // Put back on mutex hold list in proper place
                if (owner != 0) {
                    id = SYNC_PINDEX(owner);
                    if (id && id < process_vector.nentries && VECP(prp, &process_vector, id)) {
                        thp = vector_lookup(&prp->threads, SYNC_TID(owner));
                        if (thp != NULL) {
                            mutex_holdlist_add(thp, syp);
                            first = pril_first(&syp->waiting);
                            first->args.mu.owner = owner;
                        }
                    }
                }
            } else {
                thp->priority = (uint8_t)prio;
            }
            break;
        }

    default:
        thp->priority = (uint8_t)prio;
    }
    chk_dispatch(1);
}

int rdecl stop_one_thread(tProcess * prp, int tid, unsigned flags, unsigned iflags)
{
    tThread *thp, *thp2;


    chk_lock();
    if ((tid < prp->threads.nentries) && (thp = VECP2(thp2, &prp->threads, tid))) {
        if ((thp == thp2) || (thp->flags & QRV_FLG_THR_WAAA)) {
            thp->flags |= QRV_FLG_THR_TO_BE_STOPPED | flags;
            thp->internal_flags |= iflags;
#if CONFIG_PROCESSORS_MAX > 1
            if (thp->state == STATE_RUNNING && thp != get_active_thread(get_cpunum())) {
                SENDIPI(thp->runcpu, IPI_RESCHED);
            }
#endif
            return 1;
        }
    }
    return 0;
}

void rdecl stop_threads(tProcess * prp, unsigned flags, unsigned iflags)
{
    int tid;

    for (tid = 0; tid < prp->threads.nentries; ++tid) {
        stop_one_thread(prp, tid, flags, iflags);
    }
}


int rdecl cont_one_thread(tProcess * prp, int tid, unsigned flags)
{
    tThread *thp, *thp2;

    chk_lock();
    if ((tid < prp->threads.nentries) && (thp = VECP2(thp2, &prp->threads, tid))) {
        if ((thp == thp2) || (thp->flags & QRV_FLG_THR_WAAA)) {
            if ((prp->flags & (QRV_FLG_PROC_STOPPED | QRV_FLG_PROC_DEBUG_STOPPED | QRV_FLG_PROC_COREDUMP)) == 0) {
                thp->flags &= ~flags;
                if ((thp->flags & (QRV_FLG_THR_FROZEN | QRV_FLG_THR_THREADS_HOLD)) == 0) {
                    thp->flags &= ~QRV_FLG_THR_TO_BE_STOPPED;
                    if (thp->state == STATE_STOPPED) {
                        ready(thp);
                    }
                }
            }
            return 1;
        }
    }
    return 0;
}


void rdecl cont_threads(tProcess * prp, unsigned flags)
{
    int tid;

    for (tid = 0; tid < prp->threads.nentries; ++tid) {
        cont_one_thread(prp, tid, flags);
    }
}

/**
//
// Set the runmask for the calling thread.
//*/
int rdecl set_runmask(tThread * thp, unsigned runmask)
{
    tThread *act = get_active_thread(get_cpunum());

    // Must specify at least one available processor.
    if ((runmask & LEGAL_CPU_BITMASK) == 0) {
        kererr(act, EINVAL);
        return -1;
    }

    // We keep an inverted copy of the mask internally.
    thp->runmask = ~runmask;

#if CONFIG_PROCESSORS_MAX > 1
    // If we are on a CPU which we have masked then force us off!
    if (thp->runmask & (1 << thp->runcpu)) {
        if (thp == act) {
            act->state = STATE_STOPPED;
            _TRACE_TH_EMIT_STATE(thp, STOPPED);
            //No need to update thp->timestamp_last_block since block() below will do it.
            block();
            ready(thp);
        } else if (thp->state == STATE_RUNNING) {
            SENDIPI(thp->runcpu, IPI_RESCHED);
        }
    }
#endif

    return 0;
}

/* in priority-based sheduling, a thread may always run, if it's got the priority */
static int rdecl may_thread_run_default(tThread * thp)
{
    return 1;
}

/** provide a target for the sched_trace_initial_parms() function pointer. In our case, there are no global
 * parms that need tracing.
 */
void sched_trace_initial_parms_default()
{
}


static void rdecl debug_moduleinfo_default(tProcess * prp, tThread * thp, void *dbg)
{
    if (thp == NULL) {          // tProcess-level information
        memset(dbg, 0, sizeof(((debug_process_t *) NULL)->extsched));
    } else {                    // tThread-level information
        memset(dbg, 0, sizeof(((debug_thread_t *) NULL)->extsched));
    }
}

/**
 * Initialize the scheduler callbacks
 */

tDispatch *init_scheduler_default(void)
{
    tDispatch *dpp;


    /* Init function pointers */
    ready = ready_default;
    block_and_ready = block_and_ready_default;
    select_thread = select_thread_default;
    mark_running = mark_running_default;
    adjust_priority = adjust_priority_default;
    resched = resched_default;
    yield = yield_default;
    may_thread_run = may_thread_run_default;
    sched_trace_initial_parms = sched_trace_initial_parms_default;
    debug_moduleinfo = debug_moduleinfo_default;

    dpp = _scalloc(sizeof(*dpp));
    scheduler_type = SCHEDULER_TYPE_DEFAULT;
    return dpp;
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(stop_threads);
#endif
