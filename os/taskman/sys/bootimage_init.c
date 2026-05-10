/*
 * bootimage_init — initialize the boot image and spawn /rd/init.
 *
 * QRV-OS uses a CPIO archive instead of the QNX IFS format.
 * The CPIO romfs is mounted at /rd/ by cpiofs_init().
 *
 * Spawning /rd/init is deferred via a pulse: bootimage_init() runs
 * before the dispatch loop, but open() and spawn() require it to
 * be running. The pulse is delivered after message_start() enters
 * the dispatch loop.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <fcntl.h>
#include <share.h>
#include <spawn.h>
#include <string.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/pathmgr.h>
#include <sys/procmsg.h>
#include <externs.h>
#include <struct.h>

/* Provided by taskman/path/cpiofs.c */
int cpiofs_init(void);
int sysfs_init(void);

static volatile int bootimage_started;

static int bootimage_start(message_context_t *ctp, int code,
                           unsigned flags, void *handle)
{
    int fds[3];
    pid_t pid;
    struct inheritance inherit;
    char *argv[] = { "init", NULL };

    (void)ctp; (void)code; (void)flags; (void)handle;

    /* Guard against duplicate pulse delivery (SMP race in MsgReceive) */
    if (__sync_lock_test_and_set(&bootimage_started, 1))
        return 0;

    if (proc_thread_pool_reserve() != 0) {
        kprintf("bootimage_start: proc_thread_pool_reserve FAILED\n");
        return -1;
    }

    /* CPIO is now mounted at / directly; the previous /rd→/* bridge
     * symlinks are no longer needed (bin/, sbin/, lib/ are top-level
     * in the archive).
     *
     * /etc → /usr/conf and /home → /usr/home are cross-fs links
     * (cpio root vs fs-qrv at /usr) so install them at the path-mgr
     * level rather than baking them into the cpio archive. */
    pathmgr_symlink("/usr/conf", "/etc");
    pathmgr_symlink("/usr/home", "/home");

    /* /dev/console initially points to /dev/text (kernel SBI console).
     * After devc-ser8250 starts, "reopen /dev/ser1" updates the symlink
     * to the interrupt-driven driver. */
    if (pathmgr_symlink("/dev/text", "/dev/console") == -1)
        kprintf("bootimage: WARNING: /dev/console symlink failed (%d)\n", errno);

    /* Open /dev/console for stdin, stdout, stderr */
    kprintf("bootimage_start: opening /dev/console\n");
    fds[0] = sopen("/dev/console", O_RDWR, SH_DENYNO);
    if (fds[0] == -1) {
        kprintf("bootimage: cannot open /dev/console (%d)\n", errno);
        proc_thread_pool_reserve_done();
        return -1;
    }
    fds[1] = fds[2] = fds[0];

    memset(&inherit, 0, sizeof(inherit));
    inherit.flags = SPAWN_SETSID | SPAWN_TCSETPGROUP;

    pid = spawn("/sbin/init", 3, fds, &inherit, argv, environ);
    if (pid < 0) {
        kprintf("bootimage: cannot spawn /sbin/init (pid=%d errno=%d)\n", pid, errno);
    } else {
        kprintf("bootimage: spawned /sbin/init (pid %d)\n", pid);
    }

    close(fds[0]);
    proc_thread_pool_reserve_done();
    return 0;
}

void bootimage_init(void)
{
    int code;

    if (cpiofs_init() == -1)
        crash();

    if (sysfs_init() == -1)
        crash();

    code = pulse_attach(dpp, MSG_FLAG_ALLOC_PULSE, 0, bootimage_start, NULL);
    if (code == -1)
        crash();

    MsgSendPulse(PROCMGR_COID, PROC_INIT_PRIORITY, code, 0);
}
