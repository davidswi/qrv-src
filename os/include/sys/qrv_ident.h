/*
 * QRV-OS binary identification section
 *
 * Every QRV-OS binary (executables, shared libraries, kernel extensions)
 * must contain a ".qrv" ELF section identifying it as a QRV binary.
 * This replaces QNX's ELF note-based identification (QNT_* in elf_notes.h).
 *
 * Usage (source-level):
 *
 *   #include <sys/qrv_ident.h>
 *   QRV_IDENT(QRV_TYPE_EXEC, 0, 1);
 *
 * Usage (post-link, for pre-built binaries):
 *
 *   objcopy --add-section .qrv=qrv_ident.bin \
 *           --set-section-flags .qrv=noload,readonly binary
 */

#ifndef _SYS_QRV_IDENT_H
#define _SYS_QRV_IDENT_H

#include <stdint.h>

#define QRV_MAGIC	0x51525600	/* "QRV\0" */

/*
 * Binary types
 */
#define QRV_TYPE_EXEC	1	/* Executable */
#define QRV_TYPE_SHLIB	2	/* Shared library */
#define QRV_TYPE_QKX	3	/* Kernel extension (.qkx) */

/*
 * Flags
 */
#define QRV_FLAG_STATIC	0x00000001	/* Statically linked */

/*
 * The .qrv section contents (32 bytes, fixed size)
 */
struct qrv_ident {
    uint32_t qi_magic;		/* QRV_MAGIC */
    uint16_t qi_version;	/* Struct version (1) */
    uint16_t qi_type;		/* QRV_TYPE_* */
    uint32_t qi_flags;		/* QRV_FLAG_* */
    uint32_t qi_abi_version;	/* Minimum kernel ABI version required */
    uint8_t  qi_reserved[16];	/* Reserved, must be zero */
};

/*
 * Source-level macro to embed the .qrv section.
 *
 *   type:  QRV_TYPE_EXEC, QRV_TYPE_SHLIB, or QRV_TYPE_QKX
 *   flags: QRV_FLAG_* or 0
 *   abi:   minimum kernel ABI version (start with 1)
 */
#define QRV_IDENT(type, flags, abi)					\
    __attribute__((section(".qrv"), used))				\
    static const struct qrv_ident _qrv_ident = {			\
	.qi_magic	= QRV_MAGIC,					\
	.qi_version	= 1,						\
	.qi_type	= (type),					\
	.qi_flags	= (flags),					\
	.qi_abi_version	= (abi),					\
    }

#endif /* _SYS_QRV_IDENT_H */
