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
 *  elf_qrv.h — ELF native machine type for QRV-OS
 */
#ifndef __ELF_QRV_H_INCLUDED
#define __ELF_QRV_H_INCLUDED

#if defined(__X86__)
#define EM_NATIVE		EM_386
#elif defined(__RISCV__)
#define EM_NATIVE		EM_RISCV
#else
#error CPU not supported
#endif

#define ELFDATANATIVE	ELFDATA2LSB

#endif
