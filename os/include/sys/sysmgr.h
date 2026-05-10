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
 *  sys/sysmgr.h
 *

 */
#ifndef __SYSMGR_H_INCLUDED
#define __SYSMGR_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef _UNISTD_H_INCLUDED
#include <unistd.h>
#endif

__BEGIN_DECLS

extern int sysmgr_reboot(void);
extern int sysmgr_cpumode(int __cpumode);
extern int sysmgr_confstr_set(int __cmd, int __name, const char *__str);
extern int sysmgr_sysconf_set(int __cmd, int __name, long __value);
extern int sysmgr_console_set(const char *__path);

__END_DECLS

#endif
