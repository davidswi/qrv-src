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

#ifndef _QRV_CORE_H
#define _QRV_CORE_H

#include <sys/platform.h>
#include <sys/types.h>
#include <sys/states.h>
#include <limits.h>

typedef _Paddrt         paddr_t;
typedef _Paddr32t       paddr32_t;
typedef _Paddr64t       paddr64_t;

#ifndef _NULL
#define _NULL		0
#endif

#ifndef _WCMAX
#define _WCMAX		0x7fffffff
#endif

#if _WCMAX == 0x7fffffff
#define _WCMIN		0
#else
#define _WCMIN		(-_WCMAX - 1)
#endif

#undef __OFF_T
#undef __INO_T
#undef __BLKCNT_T
#undef __FSBLKCNT_T
#undef __FSFILCNT_T
#if _FILE_OFFSET_BITS - 0 == 64
#define __OFF_T			_Int64t
#define __INO_T			_Uint64t
#define __BLKCNT_T		_Uint64t
#define __FSBLKCNT_T	_Uint64t
#define __FSFILCNT_T	_Uint64t
#define __OFF_BITS__	64
#elif !defined _FILE_OFFSET_BITS || _FILE_OFFSET_BITS - 0 == 32
#define __OFF_T			_Int32t
#define __INO_T			_Uint32t
#define __BLKCNT_T		_Uint32t
#define __FSBLKCNT_T	_Uint32t
#define __FSFILCNT_T	_Uint32t
#define __OFF_BITS__	32
#else
#error _FILE_OFFSET_BITS value is unsupported
#endif

typedef struct iovec {
    void *iov_base;
    size_t iov_len;
} iov_t;

/* File position */
struct fpos_t {
    _off64_t    _Off;
    mb_state_t  _Wstate;
};

/*
 * Signal structures
 */
typedef struct _stack {
    void        *ss_sp;
    size_t      ss_size;
    int         ss_flags;
} stack_t;

/* These are C99 types */

typedef _Int8t _Intleast8t;
typedef _Uint8t _Uintleast8t;
typedef _Int8t _Intfast8t;
typedef _Uint8t _Uintfast8t;

typedef _Int16t _Intleast16t;
typedef _Uint16t _Uintleast16t;
typedef _Int16t _Intfast16t;
typedef _Uint16t _Uintfast16t;

typedef _Int32t _Intleast32t;
typedef _Uint32t _Uintleast32t;
typedef _Int32t _Intfast32t;
typedef _Uint32t _Uintfast32t;

typedef _Int64t _Intleast64t;
typedef _Uint64t _Uintleast64t;
typedef _Int64t _Intfast64t;
typedef _Uint64t _Uintfast64t;

typedef _Int64t _Intmaxt;
typedef _Uint64t _Uintmaxt;

struct _clockadjust {
    unsigned long tick_count;
    long          tick_nsec_inc;
};

struct _itimer {
    uint64_t    nsec;
    uint64_t    interval_nsec;
};

struct _cred_info {
    uid_t ruid;
    uid_t euid;
    uid_t suid;
    gid_t rgid;
    gid_t egid;
    gid_t sgid;
    uint32_t ngroups;
    gid_t grouplist[__NGROUPS_MAX];
};



struct _timer_info {
    struct _itimer	itime;
    struct _itimer	otime;
    uint32_t		flags;
    int32_t		tid;
    int32_t		notify;
    clockid_t		clockid;
    uint32_t		overruns;
    struct sigevent	event;
};

#if defined(__GNUC__) || defined(__INTEL_COMPILER)
#define __SECSTR(__sec, __s) __asm__(".section " #__sec ";.asciz \"" __s "\";.previous")
#endif

__BEGIN_DECLS

#define QRV_TIMEOUT_RECEIVE		(1<<STATE_RECEIVE)
#define QRV_TIMEOUT_SEND		(1<<STATE_SEND)
#define QRV_TIMEOUT_REPLY		(1<<STATE_REPLY)
#define QRV_TIMEOUT_SIGSUSPEND		(1<<STATE_SIGSUSPEND)
#define QRV_TIMEOUT_SIGWAITINFO	(1<<STATE_SIGWAITINFO)
#define QRV_TIMEOUT_NANOSLEEP		(1<<STATE_NANOSLEEP)
#define QRV_TIMEOUT_MUTEX		(1<<STATE_MUTEX)
#define QRV_TIMEOUT_CONDVAR		(1<<STATE_CONDVAR)
#define QRV_TIMEOUT_JOIN		(1<<STATE_JOIN)
#define QRV_TIMEOUT_INTR		(1<<STATE_INTR)
#define QRV_TIMEOUT_SEM		(1<<STATE_SEM)

struct _msg_info {          /* _msg_info    _server_info */
    _Uint32t nd;                /*  client      server */
    _Uint32t srcnd;             /*  server      n/a */
    pid_t pid;                  /*  client      server */
    _Int32t tid;                /*  thread      n/a */
    _Int32t chid;               /*  server      server */
    _Int32t scoid;              /*  server      server */
    _Int32t coid;               /*  client      client */
    _Uint32t msglen;            /*  msg         n/a */
    _Uint32t srcmsglen;         /*  thread      n/a */
    _Uint32t dstmsglen;         /*  thread      n/a */
    _Int16t priority;           /*  thread      n/a */
    uint16_t flags;              /*  n/a         client */
    _Uint32t reserved;
};

#define _server_info	_msg_info
#define QRV_MI_ENDIAN_BIG	0x00000001  /* Same as QRV_CI_ENDIAN_BIG */
#define QRV_MI_ENDIAN_DIFF	0x00000002
#define QRV_MI_NET_CRED_DIRTY	0x00000200
#define QRV_MI_UNBLOCK_REQ	0x00000100

typedef struct _client_info {
    _Uint32t nd;
    pid_t pid;
    pid_t sid;
    _Uint32t flags;
    struct _cred_info cred;
} tClientInfo;

#define QRV_FLG_CI_ENDIAN_BIG		0x00000001  /* Same as QRV_MI_ENDIAN_BIG */
#define QRV_FLG_CI_BKGND_PGRP		0x00000004
#define QRV_FLG_CI_ORPHAN_PGRP		0x00000008
#define QRV_FLG_CI_STOPPED		0x00000080

struct _vtid_info {
    _Int32t tid;
    _Uint32t coid;
    _Uint32t priority;
    _Uint32t srcmsglen;
    _Int32t keydata;
    _Uint32t srcnd;
    _Uint32t dstmsglen;
    _Int32t zero;
};

#define QRV_TIMER_SEARCH		0x00000001
#define QRV_TIMER_RESET_OVERRUNS	0x00000002

/* struct _sighandler_info removed — signal trampoline eliminated */

struct _sched_info {
    int priority_min;
    int priority_max;
    _Uint64t interval;
    int priority_priv;
    int reserved[11];
};

#define QRV_TI_ACTIVE			0x00000001
#define QRV_TI_ABSOLUTE		0x00000002
#define QRV_TI_EXPIRED			0x00000004
#define QRV_TI_TOD_BASED		0x00000008
#define QRV_TI_TARGET_PROCESS		0x00000010

/*
 * Definitions for type and subtype of any pulse.
 * We keep the codes away from the defined SI_ signal codes to prevent
 * confusion.
 */
#define _PULSE_TYPE		0
#define _PULSE_SUBTYPE		0
#define _PULSE_CODE_UNBLOCK	(-32)   /* value - rcvid */
#define _PULSE_CODE_DISCONNECT	(-33)   /* value - server connection */
#define _PULSE_CODE_THREADDEATH	(-34)   /* value - thread id */
#define _PULSE_CODE_COIDDEATH	(-35)   /* value - coid */
#define _PULSE_CODE_NET_ACK	(-36)   /* value - vtid; not in use anymore */
#define _PULSE_CODE_NET_UNBLOCK	(-37)   /* value - vtid */
#define _PULSE_CODE_NET_DETACH	(-38)   /* value - coid */
#define _PULSE_CODE_PROC_TERMINATED (-39) /* value - terminated process pid */
#define _PULSE_CODE_SIGNAL	(-40)   /* value - signo | (sender_pid << 16) */

#define _PULSE_CODE_MINAVAIL	0       /* QRV managers will never use this range */
#define _PULSE_CODE_MAXAVAIL	127

struct _pulse {
    _Uint16t type;
    _Uint16t subtype;
    _Int8t code;
    _Uint8t zero[3];
    union sigval value;
    _Int32t scoid;
};


/*
 * Define interrupt flags.
 */
#define QRV_HARD_FLAGS_END		0x01

/*
 * Define flags which can be applied to a pulse type.
 */
#define QRV_PULSE_IF_UNIQUE	0x1000
#define QRV_PULSE_REPLACE	0x2000

/*
 * Define the flags of a process (tProcess.flags)
 */
#define QRV_FLG_PROC_NOCLDSTOP		1U
#define QRV_FLG_PROC_LOADING		2U
#define QRV_FLG_PROC_TERMING		4U
#define QRV_FLG_PROC_ZOMBIE		8U
#define QRV_FLG_PROC_NOZOMBIE		0x10U
#define QRV_FLG_PROC_FORKED		0x20U
#define QRV_FLG_PROC_ORPHAN_PGRP	0x40U
#define QRV_FLG_PROC_STOPPED		0x80U
#define QRV_FLG_PROC_DEBUG_STOPPED	0x100U
#define QRV_FLG_PROC_BKGND_PGRP		0x200U
#define QRV_FLG_PROC_NO_LIMITS		0x400U
#define QRV_FLG_PROC_CONTINUED		0x800U
#define QRV_FLG_PROC_CHECK_INTR		0x1000U
#define QRV_FLG_PROC_COREDUMP		0x2000U
#define QRV_FLG_PROC_PTRACED		0x4000U
#define QRV_FLG_PROC_RING0		0x8000U
#define QRV_FLG_PROC_SLEADER		0x10000U
#define QRV_FLG_PROC_WAITINFO		0x20000U
#define QRV_FLG_PROC_VFORKED		0x40000U
#define QRV_FLG_PROC_DESTROYALL		0x80000U
#define QRV_FLG_PROC_NOCOREDUMP		0x100000U
#define QRV_FLG_PROC_NOCTTY		0x200000U
#define QRV_FLG_PROC_WAITDONE		0x400000U
#define QRV_FLG_PROC_TERM_WAITING	0x800000U
#define QRV_FLG_PROC_THREADWATCH	0x80000000U

/*
 * Define the flags of a thread tThread.flags
 */
#define QRV_FLG_THR_INTR_PENDING	0x00010000U
#define QRV_FLG_THR_DETACHED		0x00020000U
#define QRV_FLG_THR_THREADS_HOLD	0x00100000U
#define QRV_FLG_THR_UNBLOCK_REQ		0x00400000U
#define QRV_FLG_THR_ALIGN_FAULT		0x01000000U
#define QRV_FLG_THR_SSTEP		0x02000000U
#define QRV_FLG_THR_ALLOCED_STACK	0x04000000U
#define QRV_FLG_THR_NOMULTISIG		0x08000000U
#define QRV_FLG_THR_FROZEN		0x10000000U
#define QRV_FLG_THR_IOPRIV		0x80000000U

/*
 * Thread Control commands
 */
#define QRV_TCTL_IO				1
#define QRV_TCTL_THREADS_HOLD			2
#define QRV_TCTL_THREADS_CONT			3
#define QRV_TCTL_RUNMASK			4
#define QRV_TCTL_ALIGN_FAULT			5
#define QRV_TCTL_RUNMASK_GET_AND_SET		6
#define QRV_TCTL_PERFCOUNT			7
#define QRV_TCTL_ONE_THREAD_HOLD		8
#define QRV_TCTL_ONE_THREAD_CONT		9
#define QRV_TCTL_RUNMASK_GET_AND_SET_INHERIT	10
#define QRV_TCTL_NAME				11
#define QRV_TCTL_RESERVED			0x80000000


/*
 * Limit on the maximum number of characters for a thread name
 */
#define QRV_FLG_THREAD_NAME_MAX			100

struct _thread_name {
    int new_name_len;
    int name_buf_len;
    char name_buf[1];
};

/*
 * Where 'size' must be the precise value required
 * to define the number of cpus currently on the
 * system: eg. RMSK_SIZE(_syspage_ptr->num_cpu).
 */
struct _thread_runmask {
    unsigned int size;
/*	unsigned	runmask[size];		*/
/*	unsigned	inherit_mask[size];	*/
};

#define RMSK_SIZE(num_cpu)	(((unsigned)(num_cpu) - 1U) / __INT_BITS__ + 1U)

/* Where 'cpu' is zero based */
#define RMSK_SET(cpu, p)	((p)[(cpu) / __INT_BITS__] |= \
		(1U << ((cpu) % __INT_BITS__)))

#define RMSK_CLR(cpu, p)	((p)[(cpu) / __INT_BITS__] &= \
		~(1U << ((cpu) % __INT_BITS__)))

#define RMSK_ISSET(cpu, p)	((p)[(cpu) / __INT_BITS__] & \
		(1U << ((cpu) % __INT_BITS__)))

/*
 * Define channel flags
 */
#define QRV_FLG_CHF_FIXED_PRIORITY	0x0001U
#define QRV_FLG_CHF_UNBLOCK		0x0002U
#define QRV_FLG_CHF_THREAD_DEATH	0x0004U
#define QRV_FLG_CHF_DISCONNECT		0x0008U
#define QRV_FLG_CHF_NET_MSG		0x0010U
#define QRV_FLG_CHF_SENDER_LEN		0x0020U
#define QRV_FLG_CHF_COID_DISCONNECT	0x0040U
#define QRV_FLG_CHF_REPLY_LEN		0x0080U
#define QRV_FLG_CHF_STICKY		0x0100U
#define QRV_FLG_CHF_ASYNC_NONBLOCK	0x0200U
#define QRV_FLG_CHF_ASYNC		0x0400U
#define QRV_FLG_CHF_GLOBAL		0x0800U


/*
 * Define connect flags
 */
#define QRV_FLG_COF_CLOEXEC		0x0001U
#define QRV_FLG_COF_DEAD		0x0002U
#define QRV_FLG_COF_NOSHARE		0x0040U
#define QRV_FLG_COF_NETCON		0x0080U
#define QRV_FLG_COF_NONBLOCK		0x0100U
#define QRV_FLG_COF_ASYNC		0x0200U
#define QRV_FLG_COF_GLOBAL		0x0400U

/* If the 2nd from top bit is set then we don't use the fd connection vector */
#define QRV_SIDE_CHANNEL		((~0u ^ (~0u >> 1)) >> 1)

/* If the 2nd from top bit is set in the channel id, then it is a global channel */
#define QRV_GLOBAL_CHANNEL		((~0u ^ (~0u >> 1)) >> 1)


/*
 * Define flags of a timeout
 * The first n bits are reserved for (1L << thp->state)
 */
#define QRV_FLG_TIMEOUT_MASK		((1 << STATE_MAX) - 1)
#define QRV_FLG_TIMEOUT_ACTIVE		(1 << STATE_MAX)
#define QRV_FLG_TIMEOUT_IMMEDIATE	(1 << (STATE_MAX+1))

/*
 * Flag bits for InterruptAttachThread
 */
#define QRV_INTR_FLAGS_END		0x01
#define QRV_INTR_FLAGS_NO_UNMASK	0x02
#define QRV_INTR_FLAGS_PROCESS		0x04
#define QRV_INTR_FLAGS_TRK_MSK		0x08
#define QRV_INTR_FLAGS_EXCLUSIVE	0x10

/*
 * System independent interrupt classes for InterruptAttach[Event]
 */
#define QRV_INTR_CLASS_EXTERNAL	(0x0000UL << 16)
#define QRV_INTR_CLASS_SYNTHETIC	(0x7fffUL << 16)

#define QRV_INTR_SPARE			(QRV_INTR_CLASS_SYNTHETIC|0xffff)

#define QRV_HOOK_TRACE			(QRV_INTR_CLASS_SYNTHETIC|0)
#define QRV_HOOK_IDLE			(QRV_INTR_CLASS_SYNTHETIC|1)
#define QRV_HOOK_LAST			(QRV_INTR_CLASS_SYNTHETIC|1)

/*
 * Define flags for MsgReadiov
 */
#define QRV_READIOV_SEND		0
#define QRV_READIOV_REPLY		1

struct _clockperiod {
    unsigned long nsec;
    long fract;
};

/*
 * Limits
 */
#define LIMITS_PROCESS		0
#define LIMITS_THREAD		1
#define LIMITS_TIMER		2
#define LIMITS_PULSE		3
#define LIMITS_SYNC		4
#define LIMITS_CONNECT		5
#define LIMITS_CHANNEL		6
#define LIMITS_INTERRUPT	7
#define LIMITS_SYNCEVENT	8
#define LIMITS_NUM		9

/*
 * Operation to tell MsgKeyData to verify instead of calculate
 */
#define QRV_KEYDATA_VERIFY	0
#define QRV_KEYDATA_CALCULATE	1

/*
 * Sync Control commands
 */
#define QRV_SCTL_SETPRIOCEILING		1   /* mutex    const int *prioceiling */
#define QRV_SCTL_GETPRIOCEILING		2   /* mutex    int *prioceiling */
#define QRV_SCTL_SETEVENT		3   /* mutex    struct sigevent *event */

struct iovec;
struct _asyncmsg_connection_descriptor;
union _channel_connect_attr;

/* QRV_VERSION is defined in <qrv_version.h> as (major<<16 | minor<<8 | patch) */
#include <qrv_version.h>

#define SYSMGR_PID      1
#define SYSMGR_CHID     1
#define SYSMGR_COID     QRV_SIDE_CHANNEL   /* System process connection is always the first side channel */
#define SYSMGR_HANDLE   0

__END_DECLS

/*
 * Function prototypes for all kernel calls.
 * Suppressed by _QRV_NO_SYSCALL_PROTOS (used by kercalls.c which
 * provides generic void* implementations).
 */
#ifndef _QRV_NO_SYSCALL_PROTOS
/* Debug print via kernel console (syscall 3, __KER_DBGPRINT) */
extern void dbgprint(const char *__str, size_t __len);

/* Formatted debug print (vsnprintf + dbgprint) */
extern void dbgprintf(const char *__fmt, ...) __attribute__((__format__(__printf__, 1, 2)));

extern int ChannelCreate(unsigned __flags);
extern int ChannelCreate_r(unsigned __flags);
extern int ChannelCreateExt(unsigned __flags, mode_t __mode, size_t __bufsize, unsigned __maxnumbuf,
                            const struct sigevent *__ev, struct _cred_info *__cred);
extern int ChannelDestroy(int __chid);
extern int ChannelDestroy_r(int __chid);
extern int ConnectAttach(_Uint32t __nd, pid_t __pid, int __chid, unsigned __index, int __flags);
extern int ConnectAttach_r(_Uint32t __nd, pid_t __pid, int __chid, unsigned __index, int __flags);
#ifdef CONFIG_ASYNC_MSG
extern int ConnectAttachExt(_Uint32t __nd, pid_t __pid, int __chid, unsigned __index, int __flags,
                            struct _asyncmsg_connection_descriptor *__cd);
#endif
extern int ConnectDetach(int __coid);
extern int ConnectDetach_r(int __coid);
extern int ConnectServerInfo(pid_t __pid, int __coid, struct _server_info *__info);
extern int ConnectServerInfo_r(pid_t __pid, int __coid, struct _server_info *__info);
extern int ConnectClientInfo(int __scoid, struct _client_info *__info, int __ngroups);
extern int ConnectClientInfo_r(int __scoid, struct _client_info *__info, int __ngroups);
extern int ConnectFlags(pid_t __pid, int __coid, unsigned __mask, unsigned __bits);
extern int ConnectFlags_r(pid_t __pid, int __coid, unsigned __mask, unsigned __bits);
extern int ChannelConnectAttr(unsigned __id, union _channel_connect_attr *__old_attr,
                              union _channel_connect_attr *__new_attr, unsigned __flags);


extern int MsgSend(int __coid, const void *__smsg, size_t __sbytes, void *__rmsg, size_t __rbytes);
extern int MsgSend_r(int __coid, const void *__smsg, size_t __sbytes, void *__rmsg, size_t __rbytes);
extern int MsgSendnc(int __coid, const void *__smsg, size_t __sbytes, void *__rmsg, size_t __rbytes);
extern int MsgSendnc_r(int __coid, const void *__smsg, size_t __sbytes, void *__rmsg, size_t __rbytes);
extern int MsgSendsv(int __coid, const void *__smsg, size_t __sbytes, const struct iovec *__riov,
                     int __rparts);
extern int MsgSendsv_r(int __coid, const void *__smsg, size_t __sbytes, const struct iovec *__riov,
                       int __rparts);
extern int MsgSendsvnc(int __coid, const void *__smsg, size_t __sbytes, const struct iovec *__riov,
                       int __rparts);
extern int MsgSendsvnc_r(int __coid, const void *__smsg, size_t __sbytes, const struct iovec *__riov,
                         int __rparts);
extern int MsgSendvs(int __coid, const struct iovec *__siov, int __sparts, void *__rmsg,
                     size_t __rbytes);
extern int MsgSendvs_r(int __coid, const struct iovec *__siov, int __sparts, void *__rmsg,
                       size_t __rbytes);
extern int MsgSendvsnc(int __coid, const struct iovec *__siov, int __sparts, void *__rmsg,
                       size_t __rbytes);
extern int MsgSendvsnc_r(int __coid, const struct iovec *__siov, int __sparts, void *__rmsg,
                         size_t __rbytes);
extern int MsgSendv(int __coid, const struct iovec *__siov, int __sparts,
                    const struct iovec *__riov, int __rparts);
extern int MsgSendv_r(int __coid, const struct iovec *__siov, int __sparts,
                      const struct iovec *__riov, int __rparts);
extern int MsgSendvnc(int __coid, const struct iovec *__siov, int __sparts,
                      const struct iovec *__riov, int __rparts);
extern int MsgSendvnc_r(int __coid, const struct iovec *__siov, int __sparts,
                        const struct iovec *__riov, int __rparts);
extern int MsgReceive(int __chid, void *__msg, size_t __bytes, struct _msg_info *__info);
extern int MsgReceive_r(int __chid, void *__msg, size_t __bytes, struct _msg_info *__info);
extern int MsgReceivev(int __chid, const struct iovec *__iov, int __parts,
                       struct _msg_info *__info);
extern int MsgReceivev_r(int __chid, const struct iovec *__iov, int __parts,
                         struct _msg_info *__info);
extern int MsgReceivePulse(int __chid, void *__pulse, size_t __bytes, struct _msg_info *__info);
extern int MsgReceivePulse_r(int __chid, void *__pulse, size_t __bytes, struct _msg_info *__info);
extern int MsgReceivePulsev(int __chid, const struct iovec *__iov, int __parts,
                            struct _msg_info *__info);
extern int MsgReceivePulsev_r(int __chid, const struct iovec *__iov, int __parts,
                              struct _msg_info *__info);
extern int MsgReply(int __rcvid, int __status, const void *__msg, int __bytes);
extern int MsgReply_r(int __rcvid, int __status, const void *__msg, int __bytes);
extern int MsgReplyv(int __rcvid, int __status, const struct iovec *__iov, int __parts);
extern int MsgReplyv_r(int __rcvid, int __status, const struct iovec *__iov, int __parts);
extern int MsgReadiov(int __rcvid, const struct iovec *__iov, int __parts, int __offset,
                      int __flags);
extern int MsgReadiov_r(int __rcvid, const struct iovec *__iov, int __parts, int __offset,
                        int __flags);
extern int MsgRead(int __rcvid, void *__msg, int __bytes, int __offset);
extern int MsgRead_r(int __rcvid, void *__msg, int __bytes, int __offset);
extern int MsgReadv(int __rcvid, const struct iovec *__iov, int __parts, int __offset);
extern int MsgReadv_r(int __rcvid, const struct iovec *__iov, int __parts, int __offset);
extern int MsgWrite(int __rcvid, const void *__msg, int __bytes, int __offset);
extern int MsgWrite_r(int __rcvid, const void *__msg, int __bytes, int __offset);
extern int MsgWritev(int __rcvid, const struct iovec *__iov, int __parts, int __offset);
extern int MsgWritev_r(int __rcvid, const struct iovec *__iov, int __parts, int __offset);
extern int MsgSendPulse(int __coid, int __priority, int __code, int __value);
extern int MsgSendPulse_r(int __coid, int __priority, int __code, int __value);
extern int MsgDeliverEvent(int __rcvid, const struct sigevent *__event);
extern int MsgDeliverEvent_r(int __rcvid, const struct sigevent *__event);
extern int MsgVerifyEvent(int __rcvid, const struct sigevent *__event);
extern int MsgVerifyEvent_r(int __rcvid, const struct sigevent *__event);
extern int MsgInfo(int __rcvid, struct _msg_info *__info);
extern int MsgInfo_r(int __rcvid, struct _msg_info *__info);
extern int MsgKeyData(int __rcvid, int __oper, _Uint32t __key, _Uint32t * __newkey,
                      const struct iovec *__iov, int __parts);
extern int MsgKeyData_r(int __rcvid, int __oper, _Uint32t __key, _Uint32t * __newkey,
                        const struct iovec *__iov, int __parts);
extern int MsgError(int __rcvid, int __err);
extern int MsgError_r(int __rcvid, int __err);
extern int MsgCurrent(int __rcvid);
extern int MsgCurrent_r(int __rcvid);
extern int MsgSendAsyncGbl(int __coid, const void *__smsg, size_t __sbytes, unsigned __msg_prio);
extern int MsgSendAsync(int __coid);
extern int MsgReceiveAsyncGbl(int __chid, void *__rmsg, size_t __rbytes, struct _msg_info *__info,
                              int __coid);
extern int MsgReceiveAsync(int __chid, const struct iovec *__iov, unsigned __parts);

/* Signal* kernel calls removed — signal subsystem eliminated.
 * Stubs returning -ENOSYS exist in kercalls.c for link compatibility. */

extern int ThreadCreate(pid_t __pid, void *(*__func)(void *__arg), void *__arg,
                        const struct _thread_attr *__attr);
extern int ThreadCreate_r(pid_t __pid, void *(*__func)(void *__arg), void *__arg,
                          const struct _thread_attr *__attr);
extern int ThreadDestroy(int __tid, int __priority, void *__status);
extern int ThreadDestroy_r(int __tid, int __priority, void *__status);
extern int ThreadDetach(int __tid);
extern int ThreadDetach_r(int __tid);
extern int ThreadJoin(int __tid, void **__status);
extern int ThreadJoin_r(int __tid, void **__status);
extern int ThreadCancel(int __tid, void (*__canstub)(void));
extern int ThreadCancel_r(int __tid, void (*__canstub)(void));
extern int ThreadCtl(int __cmd, void *__data);
extern int ThreadCtl_r(int __cmd, void *__data);

struct qtime_entry;

extern int InterruptHookTrace(const struct sigevent *(*__handler) (int), unsigned __flags);
extern int InterruptHookIdle(void (*__handler)(_Uint64t *, struct qtime_entry *), unsigned __flags);
extern int InterruptAttachThread(int __intr, unsigned __flags);
extern int InterruptAttachThread_r(int __intr, unsigned __flags);
extern int InterruptDetach(int __id);
extern int InterruptDetach_r(int __id);
extern int InterruptWait(int __flags, const _Uint64t * __timeout);
extern int InterruptWait_r(int __flags, const _Uint64t * __timeout);
extern int InterruptMask(int __intr, int __id);
extern int InterruptMask_r(int __intr, int __id);
extern int InterruptUnmask(int __intr, int __id);
extern int InterruptUnmask_r(int __intr, int __id);

extern int SchedGet(pid_t __pid, int __tid, struct sched_param *__param);
extern int SchedGet_r(pid_t __pid, int __tid, struct sched_param *__param);
extern int SchedSet(pid_t __pid, int __tid, int __algorithm, const struct sched_param *__param);
extern int SchedSet_r(pid_t __pid, int __tid, int __algorithm, const struct sched_param *__param);
extern int SchedInfo(pid_t __pid, int __algorithm, struct _sched_info *__info);
extern int SchedInfo_r(pid_t __pid, int __algorithm, struct _sched_info *__info);
extern int SchedYield(void);
extern int SchedYield_r(void);
extern int SchedCtl(int __cmd, void *__data, size_t __length);
extern int SchedCtl_r(int __cmd, void *__data, size_t __length);

extern int TimerCreate(clockid_t __id, const struct sigevent *__notify);
extern int TimerCreate_r(clockid_t __id, const struct sigevent *__notify);
extern int TimerDestroy(timer_t __id);
extern int TimerDestroy_r(timer_t __id);
extern int TimerSettime(timer_t __id, int __flags, const struct _itimer *__itime,
                        struct _itimer *__oitime);
extern int TimerSettime_r(timer_t __id, int __flags, const struct _itimer *__itime,
                          struct _itimer *__oitime);
extern int TimerInfo(pid_t __pid, timer_t __id, int __flags, struct _timer_info *__info);
extern int TimerInfo_r(pid_t __pid, timer_t __id, int __flags, struct _timer_info *__info);
extern int TimerAlarm(clockid_t __id, const struct _itimer *__itime, struct _itimer *__otime);
extern int TimerAlarm_r(clockid_t __id, const struct _itimer *__itime, struct _itimer *__otime);
extern int TimerTimeout(clockid_t __id, int __flags, const struct sigevent *__notify,
                        const _Uint64t * __ntime, _Uint64t * __otime);
extern int TimerTimeout_r(clockid_t __id, int __flags, const struct sigevent *__notify,
                          const _Uint64t * __ntime, _Uint64t * __otime);

extern int SyncTypeCreate(unsigned __type, sync_t * __sync, const struct _sync_attr *__attr);
extern int SyncTypeCreate_r(unsigned __type, sync_t * __sync, const struct _sync_attr *__attr);
extern int SyncDestroy(sync_t * __sync);
extern int SyncDestroy_r(sync_t * __sync);
extern int SyncCtl(int __cmd, sync_t * __sync, void *__data);
extern int SyncCtl_r(int __cmd, sync_t * __sync, void *__data);
extern int SyncMutexEvent(sync_t * __sync, struct sigevent *event);
extern int SyncMutexEvent_r(sync_t * __sync, struct sigevent *event);
extern int SyncMutexLock(sync_t * __sync);
extern int SyncMutexLock_r(sync_t * __sync);
extern int SyncMutexUnlock(sync_t * __sync);
extern int SyncMutexUnlock_r(sync_t * __sync);
extern int SyncMutexRevive(sync_t * __sync);
extern int SyncMutexRevive_r(sync_t * __sync);
extern int SyncCondvarWait(sync_t * __sync, sync_t * __mutex);
extern int SyncCondvarWait_r(sync_t * __sync, sync_t * __mutex);
extern int SyncCondvarSignal(sync_t * __sync, int __all);
extern int SyncCondvarSignal_r(sync_t * __sync, int __all);
extern int SyncSemPost(sync_t * __sync);
extern int SyncSemPost_r(sync_t * __sync);
extern int SyncSemWait(sync_t * __sync, int __tryto);
extern int SyncSemWait_r(sync_t * __sync, int __tryto);

/* process manager private kernel interface */
extern long __Ring0(void (*func)(void *), void *__arg);

extern int ClockTime(clockid_t __id, const _Uint64t * _new, _Uint64t * __old);
extern int ClockTime_r(clockid_t __id, const _Uint64t * _new, _Uint64t * __old);
extern int ClockAdjust(clockid_t __id, const struct _clockadjust *_new, struct _clockadjust *__old);
extern int ClockAdjust_r(clockid_t __id, const struct _clockadjust *_new,
                         struct _clockadjust *__old);
extern int ClockPeriod(clockid_t __id, const struct _clockperiod *_new, struct _clockperiod *__old,
                       int __reserved);
extern int ClockPeriod_r(clockid_t __id, const struct _clockperiod *_new,
                         struct _clockperiod *__old, int __reserved);
extern int ClockId(pid_t __pid, int __tid);
extern int ClockId_r(pid_t __pid, int __tid);

/* QNET private kernel interface */
extern int NetCred(int __coid, const struct _client_info *__info);
extern int NetVtid(int __vtid, const struct _vtid_info *__info);
extern int NetUnblock(int __vtid);
extern int NetInfoscoid(int __local_scoid, int __remote_scoid);
/* NetSignalKill removed — signal subsystem eliminated */

extern int TraceEvent(int __code, ...);

#endif /* _QRV_NO_SYSCALL_PROTOS */

#endif
