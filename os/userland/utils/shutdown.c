/*
 * shutdown — shut down or reboot the system
 *
 * Sends _SYS_CMD_SHUTDOWN or _SYS_CMD_REBOOT to taskman via SYSMGR_COID,
 * which calls RebootSystem() / ShutdownSystem().
 *
 * Usage: shutdown [-h | -r]
 *   -h  halt (power off, default)
 *   -r  reboot
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/qrv_core.h>
#include <sys/sysmsg.h>

int
main(int argc, char *argv[])
{
    int reboot = 0;
    int opt;

    while ((opt = getopt(argc, argv, "hr")) != -1) {
        switch (opt) {
        case 'h':
            reboot = 0;
            break;
        case 'r':
            reboot = 1;
            break;
        default:
            fprintf(stderr, "usage: shutdown [-h | -r]\n");
            return 1;
        }
    }

    sys_cmd_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.i.type = _SYS_CMD;

    if (reboot) {
        printf("Rebooting...\n");
        msg.i.cmd = _SYS_CMD_REBOOT;
    } else {
        printf("Shutting down...\n");
        msg.i.cmd = _SYS_CMD_SHUTDOWN;
    }

    if (MsgSendnc(SYSMGR_COID, &msg.i, sizeof(msg.i), NULL, 0) == -1) {
        perror("shutdown: MsgSendnc");
        return 1;
    }

    /* Should not reach here */
    return 0;
}
