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
 *  sys/perfregs.h
 *

 */
#ifndef __PERFREGS_H_INCLUDED
#define __PERFREGS_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#include <inttypes.h>

#define PERFREGS_ENABLED_FLAG	0x80000000
#define PERFREGS_SAVED_FLAG	0x40000000

#define PERFREGS_CPUID_SHIFT	16
#define PERFREGS_PARTID_SHIFT	0

#define PERFREGS_MAKEID(cpu,part)	((cpu) << PERFREGS_CPUID_SHIFT)|((part) << PERFREGS_PARTID_SHIFT)

#endif
