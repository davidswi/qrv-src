/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <fcntl.h>
#include <share.h>
#include <sys/stat.h>
#include <sys/iomsg.h>

static int _stat(const char *path, struct stat *statl, int mode)
{
    extern int __stat_check(const struct stat *);
    struct _io_stat s;

    s.type = _IO_STAT;
    s.combine_len = sizeof s;
    s.zero = 0;

    if (_connect_combine(path, (mode_t)mode, O_NONBLOCK | O_NOCTTY,
                         SH_DENYNO, 0, 0, sizeof s, &s,
                         sizeof *statl, statl) == -1)
        return -1;
    return __stat_check(statl);
}

int lstat(const char *path, struct stat *statl)
{
    return _stat(path, statl, S_IFLNK);
}

int stat(const char *path, struct stat *statl)
{
    return _stat(path, statl, 0);
}
