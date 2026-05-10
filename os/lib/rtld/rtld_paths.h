/*
 * QRV-OS override of FreeBSD's rtld_paths.h
 *
 * Defines the search paths and naming conventions for the QRV-OS
 * dynamic linker (ld-qrv.so).
 *
 * Key differences from FreeBSD:
 *   - Hints file is /etc/ld-qrv.so.hints (not ld-elf.so.hints)
 *   - Library search path includes /proc/boot (QRV CPIO ramdisk)
 *   - The rtld binary itself is /proc/boot/ld-qrv.so.1
 *   - No compat32 / multilib support (QRV-OS is LP64 only)
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _RTLD_PATHS_H
#define _RTLD_PATHS_H

/* No compat suffixes -- QRV-OS is LP64 only */
#define _RTLD_COMPAT_LIB_SUFFIX    ""
#define _RTLD_COMPAT_ENV_SUFFIX    ""

/* Hints file for pre-cached library paths */
#define _PATH_ELF_HINTS            "/etc/ld-qrv.so.hints"

/* libmap.conf (library substitution, like FreeBSD's) */
#define _PATH_LIBMAP_CONF          "/etc/libmap.conf"

/* The rtld binary itself */
#define _BASENAME_RTLD             "ld-qrv.so.1"
#define _PATH_RTLD                 "/proc/boot/ld-qrv.so.1"

/*
 * Standard library search path.
 *
 * /lib        -- system libraries (symlink to /rd/lib during boot)
 * /usr/lib    -- additional libraries (symlink to /rd/lib during boot)
 * /rd/lib     -- CPIO ramdisk libraries (direct path)
 */
#define STANDARD_LIBRARY_PATH      "/lib:/usr/lib:/rd/lib"

/*
 * LD_ environment variable prefix.
 * FreeBSD uses "LD_" or "LD_32_" for compat.  QRV-OS uses plain "LD_".
 */
#define LD_                        "LD_"

/* Token substitution: $LIB expands to this */
#define TOKEN_LIB                  "lib"

/*
 * FreeBSD bootstrap path -- not used in QRV-OS.
 * Defined as empty to satisfy any references in ported code.
 */
#define LD_PATH_FREEBSDBOOTSTRAP   ""

/*
 * Variables exported when IN_RTLD is defined (for use by rtld.c).
 */
#ifdef IN_RTLD
extern const char *ld_elf_hints_default;
extern const char *ld_path_libmap_conf;
extern const char *ld_path_rtld;
extern const char *ld_standard_library_path;
extern const char *ld_env_prefix;
#endif

#endif                          /* _RTLD_PATHS_H */
