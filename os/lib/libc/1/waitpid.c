/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>

pid_t
waitpid(pid_t pid, int *stat_loc, int options)
{
    if (pid == -1) {
        pid = 0;
    } else if (pid == 0) {
        pid = -getpgrp();
    }
    return wait4(pid, stat_loc, options, NULL);
}
