/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/iofunc.h>
#include <devctl/dcmd_all.h>

int iofunc_devctl_default(resmgr_context_t *ctp, io_devctl_t *msg,
                          iofunc_ocb_t *ocb)
{
    return iofunc_devctl(ctp, msg, ocb, ocb->attr);
}
