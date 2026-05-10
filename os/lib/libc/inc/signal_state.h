/*
 * QRV libc — internal signal-state API.
 *
 * QRV's kernel does not deliver signals; signals are restored as a
 * pure user-space abstraction on top of the per-process pulse
 * channel.  Every QRV process already has a "system thread" (see
 * lib/libc/$ARCH/syschan_init.c) that listens on that channel.
 * This header is the contract between three parties:
 *
 *   - the system thread, which calls __libc_signal_pulse_recv()
 *     when a _PULSE_CODE_SIGNAL pulse arrives;
 *
 *   - sigaction() / sigprocmask() / raise() / kill() in lib/libc/1/,
 *     which read and edit the table;
 *
 *   - libc startup (__libc_signal_init), called once before main().
 *
 * The table itself lives in qrv/signal_state.c and is process-wide.
 * All edits take a single libc-private mutex; handlers run with the
 * mutex *released* so they can safely call back into sigaction(),
 * sigprocmask(), raise(), kill() and friends without deadlocking.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _QRV_LIBC_SIGNAL_STATE_H
#define _QRV_LIBC_SIGNAL_STATE_H

#include <signal.h>
#include <sys/types.h>

/* Initialise the table to defaults (SIG_DFL everywhere, empty mask,
   empty pending).  Called once from crt0 / syschan_init startup. */
void __libc_signal_init(void);

/* Called by the system thread when a _PULSE_CODE_SIGNAL pulse is
   received.  Updates pending, runs the handler asynchronously from
   the system thread if the signal is unblocked. */
void __libc_signal_pulse_recv(int signo, pid_t sender);

/* Synchronous in-thread dispatch.  Used by raise(): runs the
   registered handler from the calling thread, under the standard
   POSIX semantics (block sig during the handler unless SA_NODEFER). */
int __libc_signal_raise(int signo);

/* Real implementations the public sig* shims delegate to.  They take
   the libc-private signal lock for the duration. */
int __libc_sigaction(int signo, const struct sigaction *act,
                     struct sigaction *oact);
int __libc_sigprocmask(int how, const sigset_t *set, sigset_t *oset);

#endif /* _QRV_LIBC_SIGNAL_STATE_H */
