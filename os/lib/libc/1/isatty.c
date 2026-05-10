/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <devctl.h>
#include <devctl/dcmd_chr.h>
#include <errno.h>

int
isatty(int fd)
{
    if (_devctl(fd, DCMD_CHR_ISATTY, 0, 0, 0) == -1)
        return 0;
    return 1;
}
