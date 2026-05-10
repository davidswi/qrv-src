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
 *  sys/elf_notes.h
 *

 */
#ifndef __ELF_NOTES_H_INCLUDED
#define __ELF_NOTES_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __ELFTYPES_H_INCLUDED
#include <elf/elftypes.h>
#endif

__BEGIN_DECLS
#define QNX_NOTE_NAME	"QNX"
    enum Elf_qnx_note_types {
    QNT_NULL = 0,
    QNT_DEBUG_FULLPATH,
    QNT_DEBUG_RELOC,
    QNT_STACK,
    QNT_GENERATOR,
    QNT_DEFAULT_LIB,
    QNT_CORE_SYSINFO,
    QNT_CORE_INFO,
    QNT_CORE_STATUS,
    QNT_CORE_GREG,
    QNT_CORE_FPREG,
    QNT_NUM
};

typedef struct {
    _Uint8t major_version;
    _Uint8t minor_version;
    _Uint16t flags;
} generator_version;

#define QNXELF_GEN_MAJOR	1
#define QNXELF_GEN_MINOR	0

/* Generator note flags */
enum {
    QNXELF_FLAG_DYNAMIC = 0x0001,
    QNXELF_FLAG_PRIVATES = 0x0002
};

__END_DECLS
#endif
