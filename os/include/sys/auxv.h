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
 *  sys/auxv.h
 *

 *
 */
#ifndef __AUXV_H_INCLUDED
#define __AUXV_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS typedef struct {
    long a_type;
    union {
        long a_val;
        void *a_ptr;
        void (*a_fcn)(void);
    } a_un;
} auxv_t;

enum _auxv_e_at {
    AT_NULL = 0,
    AT_IGNORE,
    AT_EXECFD,
    AT_PHDR,
    AT_PHENT,
    AT_PHNUM,
    AT_PAGESZ,
    AT_BASE,
    AT_FLAGS,
    AT_ENTRY,
#if defined(__X86__)
    AT_LIBPATH = 10,
    AT_FPHW,
    AT_INTP_DEVICE,             /* SCO Sys V ABI */
    AT_INTP_INODE,              /* SCO Sys V ABI */
    AT_EXEFILE = 47,            /* QNX Extension */
    AT_DATA = 49,               /* QNX Extension */
#elif defined(__RISCV__)
    AT_INTP_DEVICE = 45,
    AT_INTP_INODE = 46,
    AT_EXEFILE = 47,
    AT_LIBPATH = 48,
    AT_DATA = 49,
#else
    #error CPU not supported
#endif
    AT_NUM
};

__END_DECLS
#endif
