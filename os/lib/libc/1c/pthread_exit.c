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


#include <stdlib.h>
#include <limits.h>
#include <pthread.h>
#include <atomic.h>
#include <sys/qrv_core.h>
#include "pthread_key.h"
#include "cpucfg.h"
/* xmtx.h removed — Dinkumware, not needed */

void pthread_exit(void *value_ptr)
{
    struct __cleanup_handler *handler;
    int loop, again;
    volatile struct _thread_local_storage *tls = LIBC_TLS();

    // Disable pthread_cancel and set cancel type to deferred
    atomic_set(&tls->__flags, PTHREAD_CANCEL_DISABLE);
    atomic_clr(&tls->__flags, PTHREAD_CANCEL_ASYNCHRONOUS); /* make defered */

    // call the cleanup handlers
    while ((handler = tls->__cleanup)) {
        tls->__cleanup = handler->__next;
        handler->__routine(handler->__save);
    }

    // Call the thread_specific_data destructor functions
    for (loop = 0, again = 1; again && loop < PTHREAD_DESTRUCTOR_ITERATIONS; loop++) {
        unsigned i;
        unsigned num;

        again = 0;
        num = min_uint(tls->__numkeys, (unsigned) _key_count);
        for (i = 0; i < num; i++) {
            void *data;
            void (*destructor)(void *);

            if ((destructor = _key_destructor[i]) && (destructor != _KEY_NONE)
                && (data = tls->__keydata[i])) {
                // Setting the data to NULL was the intention of the POSIX
                // committe, but did not make it into the POSIX spec. Doing
                // this still keeps our implementation POSIX complient, but
                // allow non-POSIX complient applications to be more efficient.
                tls->__keydata[i] = 0;

                destructor(data);
                again = 1;
            }
        }
    }

    (void) ThreadDestroy_r(0, -1, value_ptr);
#ifdef __GNUC__
    for (;;);                   /* Get gcc to shut up about a noreturn function returning */
#endif
}
