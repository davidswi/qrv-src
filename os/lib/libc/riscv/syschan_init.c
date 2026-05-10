/*
 * QRV-OS — system channel initialization and system thread
 *
 * Called from crt0 before main().  Creates the per-process system
 * channel, spawns the system thread, and registers the channel with
 * taskman so that pulses can be delivered to this process.
 *
 * The system thread receives pulses via MsgReceivePulse (pulse-only,
 * does NOT participate in thread pool management).  Child-exit pulses
 * are buffered and a condvar is signalled so that waitpid() can
 * collect them without going through procmgr.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <unistd.h>
#include <string.h>
#include <sys/qrv_core.h>
#include <sys/syspage.h>
#include <sys/procmsg.h>
#include <sys/_pthreadtypes.h>
#include <pthread.h>
#include <errno.h>
#include <sys/wait.h>

#include "signal_state.h"

/* System channel id — visible for debugging */
int __qrv_syschan_chid = -1;

/* User-settable pulse handler.  Called from the system thread for each
   pulse received on the system channel.  Set via qrv_syschan_set_handler(). */
static void (*__syschan_handler)(const struct _pulse *);

#define SYSTHRD_STACK_SIZE  4096

/* Static stack for the system thread — avoids needing malloc before main() */
static char __systhrd_stack[SYSTHRD_STACK_SIZE]
    __attribute__((aligned(16)));

/*
 * Child exit buffering — shared between the system thread and waitpid().
 *
 * The system thread receives PROC_CODE_CHILD_EXITED pulses and appends
 * to the pending list under the mutex.  waitpid() consumes entries,
 * waiting on the condvar if the list is empty.
 */

/* Must match taskman/proc/procmgr_internal.h */
#define PROC_CODE_CHILD_EXITED  (-128 + 4)  /* SI_MINAVAIL + 4 */

#define MAX_EXIT_RECORDS  16

struct exit_record {
    pid_t pid;
    int status;         /* raw exit status (0-255) */
};

static struct exit_record exit_buf[MAX_EXIT_RECORDS];
static unsigned exit_count;

pthread_mutex_t __qrv_wait_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  __qrv_wait_cv    = PTHREAD_COND_INITIALIZER;

/*
 * System thread entry point.  Receives pulses only (MsgReceivePulse).
 * Does NOT use MsgReceive — that would trigger pool thread growth.
 */
static void __systhrd_entry(void)
{
    struct _pulse pulse;

    if (__qrv_syschan_chid < 0)
        return;

    for (;;) {
        int rcvid = MsgReceivePulse(__qrv_syschan_chid,
                                    &pulse, sizeof(pulse), NULL);
        if (rcvid == -1)
            return;

        if (pulse.code == PROC_CODE_CHILD_EXITED) {
            int val = pulse.value.sival_int;
            pid_t cpid = val & 0xFFFF;
            int cstatus = (val >> 16) & 0xFF;

            pthread_mutex_lock(&__qrv_wait_mutex);
            if (exit_count < MAX_EXIT_RECORDS) {
                exit_buf[exit_count].pid = cpid;
                exit_buf[exit_count].status = cstatus;
                exit_count++;
            }
            pthread_cond_broadcast(&__qrv_wait_cv);
            pthread_mutex_unlock(&__qrv_wait_mutex);
            continue;
        }

        if (pulse.code == _PULSE_CODE_SIGNAL) {
            int val = pulse.value.sival_int;
            int signo = val & 0xFFFF;
            pid_t sender = (pid_t)((val >> 16) & 0xFFFF);
            /*
             * Hand off to the libc signal table.  The dispatcher
             * runs the registered handler from this (system) thread
             * if the signal is unblocked, or marks it pending
             * otherwise.  See lib/libc/qrv/signal_state.c.
             */
            __libc_signal_pulse_recv(signo, sender);
            if (__syschan_handler)
                __syschan_handler(&pulse);
            continue;
        }

        if (__syschan_handler)
            __syschan_handler(&pulse);
    }
}

/*
 * __qrv_wait_collect — called from waitpid()/waitid() to collect
 * a child exit record.  Blocks on condvar if nothing available
 * (unless WNOHANG is set).
 *
 * Returns the child pid, or 0 if WNOHANG and nothing available.
 * Sets *status_out to the W-encoded exit status.
 */
pid_t __qrv_wait_collect(pid_t wait_pid, int idtype, int options, int *status_out)
{
    pthread_mutex_lock(&__qrv_wait_mutex);

    for (;;) {
        /* Search buffer for a matching entry */
        for (unsigned i = 0; i < exit_count; i++) {
            int match = 0;
            switch (idtype) {
            case P_ALL:
                match = 1;
                break;
            case P_PID:
                match = (exit_buf[i].pid == wait_pid);
                break;
            }
            if (match) {
                pid_t cpid = exit_buf[i].pid;
                int cstatus = exit_buf[i].status;

                /* Remove entry by shifting the rest down */
                for (unsigned j = i; j + 1 < exit_count; j++)
                    exit_buf[j] = exit_buf[j + 1];
                exit_count--;

                pthread_mutex_unlock(&__qrv_wait_mutex);

                if (status_out)
                    *status_out = (cstatus & 0xFF) << 8;  /* W-encode */
                return cpid;
            }
        }

        /* Nothing found */
        if (options & WNOHANG) {
            pthread_mutex_unlock(&__qrv_wait_mutex);
            if (status_out)
                *status_out = 0;
            return 0;
        }

        /* Block until system thread signals a new exit */
        pthread_cond_wait(&__qrv_wait_cv, &__qrv_wait_mutex);
    }
}

/*
 * qrv_syschan_set_handler — register a pulse handler for the system channel.
 */
void qrv_syschan_set_handler(void (*handler)(const struct _pulse *))
{
    __syschan_handler = handler;
}

extern long SysCpupageGet_r(int index);
extern struct syspage_entry *_syspage_ptr;

void __qrv_syschan_init(void)
{
    int chid, coid;
    struct _proc_syschan msg;
    struct _proc_syschan_reply reply;
    iov_t siov, riov;
    struct _thread_attr attr;

    /* Reset the signal table to defaults.  Safe to call before the
       system channel exists — the table is process-wide and lives
       independently of the channel. */
    __libc_signal_init();

    /* Initialize the syspage pointer for this process. */
    if (_syspage_ptr == NULL)
        _syspage_ptr = (struct syspage_entry *)SysCpupageGet_r(CPUPAGE_SYSPAGE);

    /* Taskman (pid 1) does not need a system channel — it IS the system */
    if (getpid() == SYSMGR_PID)
        return;

    /* Create the system channel */
    chid = ChannelCreate(0);
    if (chid == -1)
        return;

    __qrv_syschan_chid = chid;

    /* Connect to taskman to register the system channel */
    coid = ConnectAttach(0, PROCMGR_PID, PROCMGR_CHID,
                         QRV_SIDE_CHANNEL | QRV_FLG_COF_CLOEXEC, 0);
    if (coid == -1)
        return;

    /* Tell taskman about our system channel */
    msg.type = _PROC_SYSCHAN;
    msg.subtype = 0;
    msg.chid = chid;

    SETIOV(&siov, &msg, sizeof(msg));
    SETIOV(&riov, &reply, sizeof(reply));

    MsgSendv(coid, &siov, 1, &riov, 1);

    /* Detach the temporary connection — taskman has stored the
       kernel channel pointer in prp->sys_chp */
    ConnectDetach(coid);

    /* Spawn the system thread */
    memset(&attr, 0, sizeof(attr));
    attr.stackaddr = __systhrd_stack;
    attr.stacksize = SYSTHRD_STACK_SIZE;
    attr.flags = PTHREAD_CREATE_DETACHED;

    ThreadCreate(0, (void *)__systhrd_entry, NULL, &attr);
}
