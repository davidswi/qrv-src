/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>     // determines whether _POSIX_SPAWN is defined or not
#ifdef _POSIX_SPAWN

#include "posix_spawnattr.h"


/*******************************************************************************
 * get/setpgroup
 *
 * behaviour as per POSIX
 *
 * Returns:
 *      EOK on success
 *      EINVAL for any invalid parameter
*/
int posix_spawnattr_getpgroup(const posix_spawnattr_t *__restrict attrp,
                              pid_t *__restrict pid_p)
{
    if (!valid_attrp(attrp) || (pid_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *pid_p = (_attrp == NULL) ? getpgrp() : _attrp->pgrp;
        return EOK;
    }
}


#endif  /* _POSIX_SPAWN */
