/*
 * raise() — synchronously raise a signal in the calling thread.
 *
 * Unlike kill(getpid(), sig), raise() runs the registered handler
 * directly from the calling thread, before returning.  This matches
 * Linux/BSD semantics and avoids a system-thread round-trip.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <signal.h>

#include "signal_state.h"

int
raise(int sig)
{
    return __libc_signal_raise(sig);
}
