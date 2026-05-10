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

#include "externs.h"
#include "mm_internal.h"


int munmap_flags_default = UNMAP_INIT_REQUIRED;

/*
 * Default mm_flags options to set
 * FUTURE: Remove BACKWARDS_COMPAT with 6.4
 */
static unsigned mm_flags_default = MM_FLAG_BACKWARDS_COMPAT | MM_FLAG_VPS;

void pageman_configure(char *cfg)
{
    int enable;
    char ch;
    unsigned flag;

    mm_flags = mm_flags_default;
    for (;;) {
        ch = *cfg++;
        enable = (ch != '~');
        if (!enable)
            ch = *cfg++;
        if (ch == '\0')
            break;
        flag = 0;
        switch (ch) {
        case 'i':
            munmap_flags_default = enable ? UNMAP_INIT_REQUIRED : UNMAP_INIT_OPTIONAL;
            break;
        case 'x':
            procmgr_stack_executable(enable);
            break;
        case 'b':
            flag = MM_FLAG_BACKWARDS_COMPAT;
            break;
        case 'l':
            flag = MM_FLAG_LOCKALL;
            break;
        case 'L':
            flag = MM_FLAG_SUPERLOCKALL;
            break;
        case 'v':
            flag = MM_FLAG_VPS;
            break;
            //RUSH3: What other config's do we need?
        default:
            break;
        }
        if (flag) {
            if (enable) {
                mm_flags |= flag;
            } else {
                mm_flags &= ~flag;
            }
        }
    }
    mm_flags_default = mm_flags;
}


