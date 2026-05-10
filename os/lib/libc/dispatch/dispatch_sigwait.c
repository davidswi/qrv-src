/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/dispatch.h>
#include <signal.h>
#include <malloc.h>
#include "dispatch.h"


int sigwait_attach(dispatch_t *dpp, sigwait_attr_t *attr, int signo,
                   int (*func)(sigwait_context_t *ctp, int fd, unsigned flags,
                               void *handle), void *handle)
{

    return 0;
}


int sigwait_detach(dispatch_t *dpp, int signo, int flags)
{

    return 0;
}

int _sigwait_handler(dispatch_context_t *ctp)
{

    return 0;
}
