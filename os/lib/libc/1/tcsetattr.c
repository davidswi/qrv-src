/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <termios.h>
#include <devctl.h>
#include <devctl/dcmd_chr.h>
#include <errno.h>

int
tcsetattr(int fd, int optact, const struct termios *termios_p)
{
    unsigned dcmd;

    switch (optact) {
    case TCSANOW:
        dcmd = DCMD_CHR_TCSETATTR;
        break;
    case TCSADRAIN:
        dcmd = DCMD_CHR_TCSETATTRD;
        break;
    case TCSAFLUSH:
        dcmd = DCMD_CHR_TCSETATTRF;
        break;
    default:
        errno = EINVAL;
        return -1;
    }

    return _devctl(fd, dcmd, (void *)termios_p, sizeof *termios_p,
                   _DEVCTL_FLAG_NORETVAL | _DEVCTL_FLAG_NOTTY);
}
