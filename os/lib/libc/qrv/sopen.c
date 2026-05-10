/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdarg.h>
#include <fcntl.h>

int sopen(const char *path, int oflag, int sflag, ...)
{
    va_list ap;
    int fd;

    va_start(ap, sflag);
    fd = _vopen(path, oflag, sflag, ap);
    va_end(ap);
    return fd;
}
