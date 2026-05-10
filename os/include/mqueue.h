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



/*
 *  mqueue.h: POSIX 1003.1b message queues and access functions
 *

 */

#if !defined _MQUEUE_H_INCLUDED
#define _MQUEUE_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#if !defined __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#if !defined _SIGNAL_H_INCLUDED
#include <signal.h>
#endif

#if !defined _FCNTL_H_INCLUDED
#include <fcntl.h>
#endif

__BEGIN_DECLS

struct mq_attr {
    long mq_maxmsg;             /* maximum number of messages stored */
    long mq_msgsize;            /* maximum message length */
    long mq_flags;
    long mq_curmsgs;            /* current number of messages stored */
    long mq_sendwait;           /* number of processes waiting to send */
    long mq_recvwait;           /* number of processes waiting to receive */
};

/* Flag definitions */
/* #define MQ_NONBLOCK         O_NONBLOCK */
#if (O_NONBLOCK & 0x1f)
#error O_NONBLOCK overlaps other flags
#endif

/* The following flags are used internally */

#define MQ_SEMAPHORE		0x0008

typedef int mqd_t;

extern mqd_t mq_open(const char *__name, int __oflag, ...);
extern int mq_close(mqd_t __mqdes);
extern int mq_send(mqd_t __mqdes, const char *__msg_ptr, size_t __msg_len, unsigned __msg_prio);
extern ssize_t mq_receive(mqd_t __mqdes, char *__msg_ptr, size_t __msg_len, unsigned *__msg_prio);
extern int mq_notify(mqd_t __mqdes, const struct sigevent *__notification);
extern int mq_getattr(mqd_t __mqdes, struct mq_attr *__mqstat);
extern int mq_setattr(mqd_t __mqdes, const struct mq_attr *__mqstat, struct mq_attr *__omqstat);
extern int mq_unlink(const char *__name);
#if defined(__EXT_POSIX1_200112)    /* Approved 1003.1d D14 */
struct timespec;
extern int mq_timedsend(mqd_t __mqdes, const char *__msg_ptr, size_t __msg_len,
                        unsigned __msg_prio, const struct timespec *__abs_timeout);
extern ssize_t mq_timedreceive(mqd_t __mqdes, char *__msg_ptr, size_t __msg_len,
                               unsigned *__msg_prio, const struct timespec *__abs_timeout);
#endif

/* non posix versions of timed send and timed receive. These are not affected by a Time-of-Day (TOD) change
 * Note: the __abs_mono_timeout parameter must be relative to the CLOCK_MONOTINIC clock. example:
 *
 *		ClockTime(CLOCK_MONOTONIC, NULL, &timenow);
 *		to.tv_sec = timenow/1000000000LL + my_timeout_secs;
 *		to.tv_nsec = timenow % 1000000000LL;
 *		result = mq_timedsend_monotonic (mq, msg, sizeof (msg), 0, &to);
 *
 */
#ifdef __EXT_QNX
extern int mq_timedsend_monotonic(mqd_t __mqdes, const char *__msg_ptr, size_t __msg_len,
                                  unsigned __msg_prio, const struct timespec *__abs_mono_timeout);
extern ssize_t mq_timedreceive_monotonic(mqd_t __mqdes, char *__msg_ptr, size_t __msg_len,
                                         unsigned *__msg_prio,
                                         const struct timespec *__abs_mono_timeout);

#endif

__END_DECLS
#endif
