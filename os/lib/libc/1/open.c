/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdarg.h>
#include <fcntl.h>
#include <share.h>

int open(const char *path, int oflag, ...)
{
    va_list ap;
    int fd;

    va_start(ap, oflag);
    fd = _vopen(path, oflag, SH_DENYNO, ap);
    va_end(ap);
    return fd;
}
