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

#ifndef _KERNEL_VARIABLES_H
#define _KERNEL_VARIABLES_H

#if defined(rdecl) || defined(KERHDR)
#error Not to be mixed with other kernel/ includes
#endif

#include <stddef.h>
#include <inttypes.h>
#include <arch/cpu_def.h>

#include <sys/fault.h>
#include <sys/debug.h>
#include <macros.h>
#include <sys/kdebug.h>
#include <debug.h>
#include <objects.h>
#include <kerext.h>
#include <proto.h>
#include <query.h>
#include "memclass.h"
#include <options.h>

extern tSoul process_souls;
extern tVector process_vector;
extern tProcMgr procmgr;
extern tMemMgr memmgr;
extern unsigned num_processors;
extern int smp_dispatch_enabled;
extern tProcess *procnto_prp;

extern unsigned user_boundary_addr;

extern const long kernel_conf_table[];

extern int munmap_flags_default;

#endif
