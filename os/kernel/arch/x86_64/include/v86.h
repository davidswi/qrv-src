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
 *  v86.h virtual 8086 mode
 *

 */

#ifndef __V86_H_INCLUDED
#define __V86_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#pragma pack(push, 0) /* natural alignment */

#define _V86_DATA_SIZE				2048
#define _V86_OPTION_CALLDIRECT_SHIFT 8

/*
 options the can be specified within the __swi argument
 of the _intr_v86() call
*/
#define _V86_OPTION_CALLDIRECT		(1 << _V86_OPTION_CALLDIRECT_SHIFT)

struct _v86reg {
	long 	edi, esi, ebp, exx, ebx, edx, ecx, eax;
	long	eip, cs, efl;
	long	esp, ss, es, ds, fs, gs;
	} ;

/*
 The following structure is located at offset 0 in physical
 memory.
*/
struct _v86_memory {
	long	rvecs[256];					/* Offset     0h */
	char	biosdata[256];				/* Offset   400h */
	char	reserved[256];				/* Offset   500h */
	char	stack[512-128-68];			/* Offset   600h */
	char	stubcode[8];				/* Offset   73ch */
	char	execcode[120];				/* Offset   744h */
	struct _v86reg reg;					/* Offset   7bch */
	char	userdata[_V86_DATA_SIZE];	/* Offset   800h */
	char	memory[0x9f000];			/* Offset  1000h  (4K) */
	char	adaptor[0x40000];			/* Offset a0000h  (640k) */
	char	bioscode[0x20000];			/* Offset e0000h */
	} ;

__BEGIN_DECLS

extern int _intr_v86(int __swi, struct _v86reg *__regs, void *__data, int __datasize);

__END_DECLS

#pragma pack(pop)

#endif

/* 
