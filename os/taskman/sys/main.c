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
#include <startup.h>
#include <sys/qrv_ident.h>
#include <sys/pathmgr.h>
#include <sched.h>

QRV_IDENT(QRV_TYPE_QKX, 0, 1);

/**
 * Main function
 */
int taskman_main(void)
{
    /*
     * Bump our priority to the taskman base (10) before creating any
     * child threads.  We arrived here running on the CPU's idle thread
     * (priority 0, set by kernel/init.c); without this, every pool
     * worker pthread_create would inherit priority 0 and the whole
     * taskman service would run at idle priority.  Matches QNX's
     * convention: procnto/taskman base priority is 10r.
     */
    {
        struct sched_param sp = { 0 };
        sp.sched_priority = 10;
        (void) SchedSet(0, 0, SCHED_RR, &sp);
    }

    if (elf_load_hook == NULL) {
        elf_load_hook = elf_load;
    }
    // Initialize message subsystem. This should be the first thing done.
    LOGF_I("taskman: message_init...\n");
    message_init();

    // Start up the rsrc database manager.  It is used for resource allocation by drivers
    LOGF_I("taskman: rsrcdbmgr_init...\n");
    rsrcdbmgr_init();

    // Initialize the system manager
    LOGF_I("taskman: sysmgr_init...\n");
    sysmgr_init();

    // Start path manager. It will handle all pathname resolutions.
    LOGF_I("taskman: pathmgr_init...\n");
    pathmgr_init();

    // Start /dev/null manager.
    devnull_init();

    // Start /dev/text manager (kernel SBI console, polling).
    devtext_init();

    // Start the tty manager.  It redirects /dev/tty to controlling terminal.
    devtty_init();

    // Start the std manager.  It handles /dev/std[in|out|err].
    devstd_init();

    // Start memory manager. It will install /dev/mem, /dev/zero and /dev/shmem/.
    memmgr_init();

    // Start process manager. It will handle process command (e.g. spawning, sessions, terminating)
    procmgr_init();

    // Start /proc/ manager. It is used for process level debugging.
    procfs_init();

    // Start CPIO filesystem manager. It's mountpoint will be /rd. TODO: how to spawn /rd/sbin/init
    LOGF_I("taskman: bootimage_init...\n");
    bootimage_init();

    // Start named semaphore manager.  It will operate at /dev/sem/.
    LOGF_I("taskman: namedsem_init...\n");
    namedsem_init();

    // Start message pool threads and wait until they are in MsgReceive.
    LOGF_I("taskman: message_start...\n");
    return message_start();
}
