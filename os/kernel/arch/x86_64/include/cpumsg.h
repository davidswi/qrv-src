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
 *  x86/cpumsg.h
 *

 */
#ifndef __X86_CPUMSG_H_INCLUDED
#define __X86_CPUMSG_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __SYSMSG_H_INCLUDED
#include _NTO_HDR_(sys/sysmsg.h)
#endif

#ifndef __SYSPAGE_H_INCLUDED
#include _NTO_HDR_(sys/syspage.h)
#endif

#ifndef __V86_H_INCLUDED
#include _NTO_HDR_(x86/v86.h)
#endif

enum {
	_X86_CPU_V86 = _CPUMSG_BASE
};

#pragma pack(push, 0) /* natural alignment */

/*
 * Message of _X86_CPU_V86
 */
struct _x86_cpu_v86 {
	_Uint16t						type;
	_Uint16t						cputype;	/* SYSPAGE_X86 */
	_Int32t							swi;
	struct _v86reg					regs;
	/* char							userdata[_V86_DATA_SIZE]; */
};

struct _x86_cpu_v86_reply {
	_Uint32t						zero[2];
	struct _v86reg					regs;
	/* char							userdata[_V86_DATA_SIZE]; */
};

typedef union {
	struct _x86_cpu_v86				i;
	struct _x86_cpu_v86_reply		o;
} x86_cpu_v86_t;

#pragma pack(pop)

#endif

/* 
