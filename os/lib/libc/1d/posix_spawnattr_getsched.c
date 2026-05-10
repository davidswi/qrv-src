/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>     // determines whether _POSIX_SPAWN is defined or not
#ifdef _POSIX_SPAWN

#include "posix_spawnattr.h"


/*******************************************************************************
 * get/setschedparam
 *
 * behaviour as per POSIX
 *
 * Returns:
 *      EOK on success
 *      EINVAL for any invalid parameter
*/
int posix_spawnattr_getschedparam(const posix_spawnattr_t *__restrict attrp,
                                  struct sched_param *__restrict sched_p)
{
    if (!valid_attrp(attrp) || (sched_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *sched_p = (_attrp == NULL) ?
                   _default_posix_spawnattr_t.sched.param :
                   _attrp->sched.param;
        return EOK;
    }
}


/*******************************************************************************
 * get/setschedpolicy
 *
 * behaviour as per POSIX
 *
 * Returns:
 *      EOK on success
 *      EINVAL for any invalid parameter
*/
int posix_spawnattr_getschedpolicy(const posix_spawnattr_t *__restrict attrp,
                                   int *__restrict policy_p)
{
    if (!valid_attrp(attrp) || (policy_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *policy_p = (_attrp == NULL) ?
                    _default_posix_spawnattr_t.sched.policy :
                    _attrp->sched.policy;
        return EOK;
    }
}


#endif  /* _POSIX_SPAWN */
