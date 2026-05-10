/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <termios.h>
#include <devctl.h>
#include <devctl/dcmd_chr.h>
#include <errno.h>
#include <sys/types.h>

int
tcgetpgrp(int fd)
{
    pid_t pgrp;

    if (_devctl(fd, DCMD_CHR_TCGETPGRP, &pgrp, sizeof pgrp,
                _DEVCTL_FLAG_NORETVAL | _DEVCTL_FLAG_NOTTY) == -1)
        return -1;
    return pgrp;
}
