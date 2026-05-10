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

#ifndef _TASKMAN_EXTERNS_H
#define _TASKMAN_EXTERNS_H

#include <stddef.h>
#include <stdlib.h>
#include <stdarg.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <malloc.h>
#include <atomic.h>
#include <gulliver.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/syspage.h>
#include <sys/netmgr.h>

#undef THREAD_POOL_PARAM_T
#define THREAD_POOL_PARAM_T		dispatch_context_t
#include <sys/dispatch.h>
#include <sys/resmgr.h>
#include <sys/iomsg.h>

#include <arch/cpu_def.h>
#include <kmutex.h>

#ifndef KERHDR
#include <objects.h>
#include <variables.h>
#include <paging.h>
#endif

#include "struct.h"
#include <proto.h>
#include "sysmgr_proto.h"
#include "procmgr_proto.h"
#include "pathmgr_proto.h"
#include "memmgr_proto.h"

#undef EXT
#undef INIT1
#undef INIT2
#undef INIT7
#undef INITSOUL

#ifndef PROCHDR
#define EXT extern
#define INIT1(a)
#define INIT2(a,b)
#define INIT7(a,b,c,d,e,f,g)
#define INITSOUL(a,b,c,d,e)
#else
#define EXT
#define INIT1(a)		= a
#define INIT2(a,b)		= { a,b }
#define INIT7(a,b,c,d,e,f,g)	= { a,b,c,d,e,f,g }
#define INITSOUL(a,b,c,d,e)	= { 0, a, 0, 0, sizeof(b), 0, c, c }
#endif

EXT int root_id;
EXT int link_root_id;
EXT paddr_t mem_free_size;
EXT dispatch_t *dpp;
EXT const char *shell_path;

EXT dev_t path_devno;

EXT unsigned guardpagesize;
extern int procmgr_scoid;

EXT int (rdecl * procfs_devctl_check_hook) (resmgr_context_t * ctp, io_devctl_t * msg,
                                            struct procfs_ocb * ocb);
EXT int (rdecl * procfs_devctl_hook) (resmgr_context_t * ctp, io_devctl_t * msg,
                                      struct procfs_ocb * ocb);

struct loader_startup;
EXT int (*elf_load_hook)(int fd, const char *path, struct loader_startup * lsp,
                         struct stat * statlocal, struct inheritance * parms);
EXT int (*sys_vendor_handler_hook)(message_context_t * ctp);

// These two variables automatically created every link in the timestamp.c file.
extern const char timestamp[];
extern const char os_version_string[];

extern unsigned __cpu_flags;

#undef INITSOUL
#define INITSOUL(a,b,c,d,e)		= { 0, a, 0, 0, sizeof(b), 0, c, c }

#ifndef INT_STRLEN_MAXIMUM
/*
 * 302 / 1000 is log10(2.0) rounded up.
 * Subtract one for the sign bit if the type is signed;
 * add one for integer division truncation;
 * add one more for a minus sign if the type is signed.
 */
#define INT_STRLEN_MAXIMUM(type)     (((sizeof(type) * CHAR_BIT) - (((type)-1) < 0)) * 302 / 1000 + 1 + (((type)-1) < 0))
#endif

/* DBGOUT — now in <kernel/log.h> */
#include <log.h>

#endif
