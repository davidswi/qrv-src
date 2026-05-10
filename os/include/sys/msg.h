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
 *  sys/msg.h    UNIX98 Message Queue Structures
 */

#ifndef _MSG_H_INCLUDED
#define _MSG_H_INCLUDED

#ifndef _IPC_H_INCLUDED
#include <sys/ipc.h>
#endif

#ifdef __EXT_XOPEN_EX

typedef unsigned long msgqnum_t;
typedef unsigned long msglen_t;

#ifdef __EXT_UNIX_MISC

/*
 *  This structure is only here for compatibility.
 */
struct msg {
    struct msg *msg_next;
    long msg_type;
    ushort_t msg_ts;
    short msg_spot;
};

#endif

struct msqid_ds {
    struct ipc_perm msg_perm;
#ifdef __EXT_UNIX_MISC
    struct msg *msg_first;
    struct msg *msg_last;
#else
    void *msg_first;
    void *msg_last;
#endif
    msglen_t msg_cbytes;
    msgqnum_t msg_qnum;
    msglen_t msg_qbytes;
    pid_t msg_lspid;
    pid_t msg_lrpid;
    time_t msg_stime;
    long msg_pad1;
    time_t msg_rtime;
    long msg_pad2;
    time_t msg_ctime;
    long msg_pad3;
    long msg_pad4[4];
};

/*
 * Message operation flags
 */
#define MSG_NOERROR		010000

/*
 * UNIX98 Prototypes.
 */
__BEGIN_DECLS
#if defined(__NYI)
extern int msgctl(int __msqid, int __cmd, struct msqid_ds *__buf);
extern int msgget(key_t __key, int __msgflg);
extern int msgrcv(int __msqid, void *__msgp, size_t __msgsz, long __msgtyp, int __msgflg);
extern int msgsnd(int __msgid, __const void *__msgp, size_t __msgsz, int __msgflg);
#endif

__END_DECLS
#endif
#endif
