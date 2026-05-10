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
 *  sys/ipc.h    UNIX98 Interprocess Communication Access Structure
 *

 */
#ifndef _IPC_H_INCLUDED
#define _IPC_H_INCLUDED

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#ifdef __EXT_XOPEN_EX

struct ipc_perm {
	uid_t	uid;
	gid_t	gid;
	uid_t	cuid;
	gid_t	cgid;
	mode_t	mode;
	uint_t	seq;
	key_t	key;
	int		_reserved[4];
};

#define IPC_PRIVATE		((key_t)0)

#define IPC_CREAT		001000
#define IPC_EXCL		002000
#define IPC_NOWAIT		004000

#define IPC_RMID		0
#define IPC_SET			1
#define IPC_STAT		2

/*
 * UNIX98 Prototypes.
 */
__BEGIN_DECLS

extern key_t ftok(__const char *__path, int __id);

__END_DECLS

#endif

#endif
