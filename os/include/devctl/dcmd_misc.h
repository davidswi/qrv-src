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
 *  dcmd_misc.h   Non-portable low-level devctl definitions
 *

 */
#ifndef __DCMD_MISC_H_INCLUDED
#define __DCMD_MISC_H_INCLUDED

#ifndef _DEVCTL_H_INCLUDED
 #include <devctl.h>
#endif

#define DCMD_MISC_MQGETATTR		__DIOF(_DCMD_MISC, 1, struct mq_attr)
#define DCMD_MISC_MQSETATTR		__DIOT(_DCMD_MISC, 2, struct mq_attr)
#define DCMD_MISC_MQSETCLOSEMSG	__DIOT(_DCMD_MISC, 4, struct { char __data[64];})

#define _INTERACT_TYPE_POINTER       0x0001          /* pointer packet */
#define _INTERACT_TYPE_KEY           0x0002          /* keyboard packet */
#define _INTERACT_TYPE_FEEDBACK      0x0004          /* LED feedback */

struct _interact_device {
    void                    *handle;
    unsigned short          type;
    unsigned short          feedback;
};

#define MAX_DEVS_PER_MGR        30
struct _interact_mgr {
    int    id;
    struct _interact_device devices[MAX_DEVS_PER_MGR];
};

#define _INTERACT_FEEDBACK_LED       0x00000001      /* LED displays */
#define _INTERACT_FEEDBACK_BELL      0x00000002      /* Freq, vol, dur */
#define _INTERACT_FEEDBACK_INTEGER   0x00000004      /* Integer display */
#define _INTERACT_FEEDBACK_STRING    0x00000008      /* string display */

#define _INTERACTTYPE           __DIOF(_DCMD_MISC, 20, struct _interact_device)
#define _INTERACTFEEDBACK       __DIOF(_DCMD_MISC, 29, unsigned long)

#endif
