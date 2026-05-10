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
 *  sys/sysmsg.h
 *

 */
#ifndef __SYSMSG_H_INCLUDED
#define __SYSMSG_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

enum _sys_bases {
    _SYSMSG_BASE = 0x0000,
    _SYSMGR_BASE = 0x0000,
    _SYSMGR_MAX = 0x000f,
    _PROCMGR_BASE = 0x0010,
    _PROCMGR_MAX = 0x003f,
    _MEMMGR_BASE = 0x0040,
    _MEMMGR_MAX = 0x006f,
    _PATHMGR_BASE = 0x0070,
    _PATHMGR_MAX = 0x009f,
    _CPUMSG_BASE = 0x00a0,
    _CPUMSG_MAX = 0x00cf,
    _RSRCDBMGR_BASE = 0x00d0,
    _RSRCDBMGR_MAX = 0x00d3,
    _SYSMSG_MAX = 0x00FF
};

enum {
    _SYS_CONF = _SYSMGR_BASE,
    _SYS_CMD,
    _SYS_LOG,
    _SYS_VENDOR,
    _SYS_CONSOLE                /* Set system console device */
};

enum {
    _SYS_SUB_GET,
    _SYS_SUB_SET
};

enum {
    _SYS_CMD_REBOOT,
    _SYS_CMD_CPUMODE,
    _SYS_CMD_SHUTDOWN
};

/*
 * Message of _SYS_CONF
 */
struct _sys_conf {
    _Uint16t type;
    _Uint16t subtype;
    _Uint32t cmd;
    _Int32t name;
    _Int32t spare;
    _Int64t value;
    /* char                         set_info[] */
};

struct _sys_conf_reply {
    _Uint32t zero[3];
    _Int32t match;
    _Int64t value;
    /* char                         get_info[] */
};

typedef union {
    struct _sys_conf i;
    struct _sys_conf_reply o;
} sys_conf_t;


/*
 * Message of_SYS_CMD
 */
struct _sys_cmd {
    _Uint16t type;
    _Uint16t cmd;
    _Uint32t mode;
};

typedef union {
    struct _sys_cmd i;
} sys_cmd_t;


/*
 * Message of _SYS_LOG
 *
 * This message matched alignments of "io_write_t" in "sys/iomsg.h".
 */
struct _sys_log {
    _Uint16t type;
    _Uint16t reserved;
    _Int32t nbytes;
    _Uint32t zero[2];
    /* unsigned char                log_data[nbytes] */
};

typedef union {
    struct _sys_log i;
    /*  nbytes is returned with MsgReply */
} sys_log_t;

/*
 * Message of _SYS_VENDOR
 *
 */
struct _sys_vendor {
    _Uint16t type;
    _Uint16t vendor_id;
    _Uint32t reserved;
    /* vendor message follows */
};

typedef union {
    struct _sys_vendor i;
} sys_vendor_t;

/*
 * Message of _SYS_CONSOLE — set the system console device.
 *
 * Updates the /dev/console symlink to point to the given path
 * (e.g. "/dev/ser1").  The caller should then "reopen /dev/console"
 * to redirect its own stdio.
 *
 * The path is sent inline after the header (variable-length message).
 */
struct _sys_console {
    _Uint16t type;              /* _SYS_CONSOLE */
    _Uint16t pathlen;           /* strlen(path) + 1 */
    /* char path[pathlen] follows */
};

struct _sys_console_reply {
    _Uint32t zero;
};

typedef union {
    struct _sys_console i;
    struct _sys_console_reply o;
} sys_console_t;

#endif
