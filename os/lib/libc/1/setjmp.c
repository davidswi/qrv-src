/*
 * QRV Operating System
 *
 * lib/libc/1/setjmp.c — C wrappers for the setjmp / longjmp family.
 *
 * The asm core lives in 1/$(ARCH)/_setjmp.S and provides _setjmp
 * and _longjmp.  This file ties them into the POSIX-flavoured
 * sigsetjmp / siglongjmp / setjmp / longjmp triplet, plus the
 * private __sigjmp_prolog hook that <setjmp.h>'s sigsetjmp macro
 * calls.
 *
 * Signal-mask semantics
 * ---------------------
 * QRV's POSIX signal API is a stub today (see include/signal.h):
 * sigprocmask() exists but the user-level pulse-listener thread
 * that backs real signal delivery is not yet in libc.  So
 * __sigjmp_prolog records "no mask saved" (env->__flg = 0) and
 * siglongjmp falls straight through to _longjmp.  When the
 * two-thread signal model lands, the two functions here are the
 * one place to teach about saving/restoring the mask.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <setjmp.h>
#include <signal.h>

/*
 * __sigjmp_prolog — invoked by the setjmp/sigsetjmp macro before
 * the asm _setjmp captures registers.  It records whether the
 * caller asked us to also save the signal mask.
 */
void
__sigjmp_prolog(sigjmp_buf env, int msk)
{
    env[0].__flg = msk ? 1 : 0;
    env[0].__msk[0] = 0;
    env[0].__msk[1] = 0;

    /*
     * When the libc pulse-listener thread + sigprocmask are real,
     * the body becomes (roughly):
     *
     *     if (msk) {
     *         sigset_t cur;
     *         sigprocmask(SIG_BLOCK, NULL, &cur);
     *         memcpy(env[0].__msk, &cur, sizeof(cur));
     *     }
     */
}

/*
 * siglongjmp — restore the saved mask if env requested it, then
 * jump.  Right now the mask side is a no-op for the same reason.
 */
__attribute__((__noreturn__))
void
siglongjmp(sigjmp_buf env, int val)
{
    /*
     * Future:
     *     if (env[0].__flg) {
     *         sigset_t saved;
     *         memcpy(&saved, env[0].__msk, sizeof(saved));
     *         sigprocmask(SIG_SETMASK, &saved, NULL);
     *     }
     */
    _longjmp(env, val);
}

/*
 * Function-form longjmp.  Callable as a real symbol from code that
 * #undefs the longjmp() macro or takes its address.  Just delegates
 * to siglongjmp — no register-save concerns since longjmp doesn't
 * return.
 *
 * Function-form setjmp() and sigsetjmp() cannot be written in plain
 * C: invoking _setjmp from a C body creates an extra stack frame
 * that _setjmp captures, and the resulting longjmp would resume
 * into a frame that has already been unwound (undefined behaviour).
 * The setjmp() / sigsetjmp() macros in <setjmp.h> sidestep this by
 * inlining the prolog and calling _setjmp directly from the
 * caller's frame; that path is the one to use.  If a real symbol
 * is ever needed it must be written in assembly.
 */

#undef longjmp

__attribute__((__noreturn__))
void
longjmp(jmp_buf env, int val)
{
    siglongjmp(env, val);
}
