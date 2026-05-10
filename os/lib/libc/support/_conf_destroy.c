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

#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <inttypes.h>
#include <sys/conf.h>

void _conf_destroy(long *list)
{
    long *head;
    long item;

    if ((head = list)) {
        while ((item = *list++) != _CONF_END) {
            switch (item & _CONF_CMD_MASK) {
            case _CONF_VALUE:
                if ((item & _CONF_NAME_MASK) == _CONF_NAME_LONG) {
                    list++;
                }
                if (item & _CONF_STR) {
                    free((void *) *list);
                }
                /* Fall through */
            case _CONF_CALL:
            case _CONF_LINK:
                list++;
                break;
            default:
                break;
            }
        }
    }
    free(head);
}
