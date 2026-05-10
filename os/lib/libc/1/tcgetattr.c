/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <termios.h>
#include <devctl.h>
#include <devctl/dcmd_chr.h>
#include <errno.h>

int
tcgetattr(int fd, struct termios *termios_p)
{
    return _devctl(fd, DCMD_CHR_TCGETATTR, termios_p, sizeof *termios_p,
                   _DEVCTL_FLAG_NORETVAL | _DEVCTL_FLAG_NOTTY);
}
