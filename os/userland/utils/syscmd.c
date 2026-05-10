/*
 * syscmd — multi-tool for QRV system-management calls.
 *
 * Wraps the small libc helpers that talk to taskman's sysmgr (and
 * peers) so that shell scripts (init, getty, anything in /etc/rc.d)
 * can drive them without each one growing its own one-off binary.
 *
 *   syscmd reopen <path>     point /dev/console at <path>
 *
 * Future verbs go here, not in new utilities.
 *
 * Note: `reopen` only updates the path-mgr-level /dev/console
 * symlink — it does NOT redirect the calling shell's own fds.
 * Use the shell's exec redirection for that:
 *
 *     syscmd reopen /dev/ser1
 *     exec </dev/ser1 >/dev/ser1 2>&1
 *
 * Two responsibilities, two lines.  syscmd owns the kernel-side
 * link, the shell owns its own fds.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/sysmgr.h>

static int verb_reopen(int argc, char *argv[]);

struct verb {
    const char *name;
    int       (*fn)(int, char **);
    const char *usage;
};

static const struct verb verbs[] = {
    { "reopen", verb_reopen, "reopen <device-path>" },
    { NULL,     NULL,        NULL                   }
};

static void
usage(void)
{
    const struct verb *v;

    fprintf(stderr, "usage: syscmd <subcommand> [args...]\n");
    fprintf(stderr, "subcommands:\n");
    for (v = verbs; v->name; v++)
        fprintf(stderr, "    %s\n", v->usage);
}

static int
verb_reopen(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "syscmd reopen: missing <device-path>\n");
        return 1;
    }
    /* sysmgr_console_set returns the MsgSendnc result: 0 on success,
     * -1 with errno set on failure.  strerror(rc) on the -1 path
     * just produces "Unknown error -1"; the real reason lives in
     * errno. */
    if (sysmgr_console_set(argv[1]) == -1) {
        fprintf(stderr, "syscmd reopen: %s: %s\n",
                argv[1], strerror(errno));
        return 1;
    }
    return 0;
}

int
main(int argc, char *argv[])
{
    const struct verb *v;

    if (argc < 2) {
        usage();
        return 1;
    }
    for (v = verbs; v->name; v++) {
        if (!strcmp(argv[1], v->name))
            return v->fn(argc - 1, argv + 1);
    }
    fprintf(stderr, "syscmd: unknown subcommand '%s'\n", argv[1]);
    usage();
    return 1;
}
