/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <termios.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/procmgr.h>
#include <sys/netmgr.h>

int tcsetsid(int fd, pid_t pid)
{
    return procmgr_session(ND_LOCAL_NODE, pid, fd,
                           PROCMGR_SESSION_TCSETSID);
}
