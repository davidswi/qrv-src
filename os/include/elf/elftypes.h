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
 *  sys/elftypes.h
 *

 */
#ifndef __ELFTYPES_H_INCLUDED
#define __ELFTYPES_H_INCLUDED

#include <sys/platform.h>

__BEGIN_DECLS typedef _Uint32t Elf32_Addr;
typedef _Uint32t Elf32_Off;
typedef _Int32t Elf32_Sword;
typedef _Uint32t Elf32_Word;
typedef _Uint16t Elf32_Half;

typedef _Uint64t Elf64_Addr;
typedef _Uint64t Elf64_Off;
typedef _Int32t Elf64_Sword;
typedef _Int64t Elf64_Sxword;
typedef _Uint32t Elf64_Word;
typedef _Uint64t Elf64_Xword;
typedef _Uint16t Elf64_Half;

__END_DECLS
#endif
