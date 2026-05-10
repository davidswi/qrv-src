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
#include "pathmgr_node.h"
#include "pathmgr_object.h"

/*
 * Find the process id of the network manager.
 */
pid_t pathmgr_netmgr_pid(void)
{
    tNode *pathnode;
    pid_t pid;

    pid = 0;
    pathnode = pathmgr_node_lookup(NULL, "dev/netmgr", PATHMGR_LOOKUP_ATTACH, NULL);
    if (pathnode != NULL) {
        if (pathnode->object != NULL) {
            pid = pathnode->object->server.pid;
        }
        pathmgr_node_detach(pathnode);
    }
    return pid;
}


