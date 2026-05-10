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
*  sys/rsrcdbmsg.h
*

*/

#ifndef __RSRCDBMSG_H_INCLUDED
#define __RSRCDBMSG_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#ifndef __SYSMSG_H_INCLUDED
#include <sys/sysmsg.h>
#endif

#define RSRCDBMGR_COID  SYSMGR_COID

enum _rsrc_command {
    RSRCDBMGR_RSRC_CMD = _RSRCDBMGR_BASE
};

/*
 Resource Request Commands
*/
#define RSRCDBMGR_REQ_MASK	0xfe00
enum _rsrc_req {
    RSRCDBMGR_REQ_CREATE = (2 << 8),
    RSRCDBMGR_REQ_DESTROY = (4 << 8),
    RSRCDBMGR_REQ_ATTACH = (6 << 8),
    RSRCDBMGR_REQ_DETACH = (8 << 8),
    RSRCDBMGR_REQ_QUERY = (10 << 8),
    RSRCDBMGR_RESERVED = (12 << 8),
    RSRCDBMGR_REQ_QUERY_NAME = (14 << 8)
};


/*
 Structures used to communicate w/ server.
*/
struct _rsrc_cmd {
    _Uint16t type;
    _Uint16t subtype;
    _Uint32t pid;
    _Uint32t nbytes;            /* Size of the message to follow  */
    _Uint32t count;             /* Number of elements in the message */
    _Uint32t index;             /* Used for query operation, start index */
};

struct _rsrc_cmd_reply {
    _Uint8t res[sizeof(struct _rsrc_cmd)];
};

typedef union {
    struct _rsrc_cmd i;
    struct _rsrc_cmd_reply o;
} rsrc_cmd_t;

#endif
