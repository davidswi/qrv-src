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
 *  sys/procmgr.h
 *

 */
#ifndef __PROCMGR_H_INCLUDED
#define __PROCMGR_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#define PROCMGR_SESSION_SETSID			0
#define PROCMGR_SESSION_TCSETSID		1
#define PROCMGR_SESSION_SETPGRP			2
#define PROCMGR_SESSION_SIGNAL_LEADER		3
#define PROCMGR_SESSION_SIGNAL_PGRP		4
#define PROCMGR_SESSION_SIGNAL_PID		5

#define PROCMGR_DAEMON_NOCHDIR			0x00000001
#define PROCMGR_DAEMON_NOCLOSE			0x00000002
#define PROCMGR_DAEMON_NODEVNULL		0x00000004
#define PROCMGR_DAEMON_KEEPUMASK		0x00000008

#define PROCMGR_EVENT_SYNC			0x00000001	/* sync() was called */
#define PROCMGR_EVENT_PATHSPACE			0x00000002  /* pathname space changed */
#define PROCMGR_EVENT_SYSCONF			0x00010000	/* a sysconf() was changed */
#define PROCMGR_EVENT_CONFSTR			0x00020000	/* a confstr() was changed */
#define PROCMGR_EVENT_DAEMON_DEATH		0x00040000	/* a process in session 1 terminated */
#define PROCMGR_EVENT_PRIVILEGED		0xffff0000

__BEGIN_DECLS

extern pid_t procmgr_guardian(pid_t __pid);
extern int procmgr_session(_Uint32t __nd, pid_t __sid, int __id, unsigned __event);
extern int procmgr_daemon(int __status, unsigned __flags);
struct sigevent;
extern int procmgr_event_notify(unsigned __flags, const struct sigevent *__event);
extern int procmgr_event_notify_add(unsigned flags, const struct sigevent *event);
extern int procmgr_event_notify_delete(int id);
extern int procmgr_event_trigger(unsigned __flags);
extern int procmgr_detach(int __status);

__END_DECLS

#endif
