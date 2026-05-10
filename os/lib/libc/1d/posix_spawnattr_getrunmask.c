/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>     // determines whether _POSIX_SPAWN is defined or not
#ifdef _POSIX_SPAWN

#include "posix_spawnattr.h"


/*
 * =============================================================================
 *
 *              The following are QNX posix_spawnattr_t extensions
 *
 * =============================================================================
*/

/*******************************************************************************
 * get/setrunmask
 *
 * Retrieves/specifies a bit mask of processors on which the spawned program
 * will/should be restricted to run on. Processor numbering starts at 0 with each
 * processor corresponding to a bit in the runmask.
 *
 * Note that this setting only takes effect if the POSIX_SPAWN_EXPLICIT_CPU flag
 * is set.
 * The default mask is 0xFFFFFFFFU indicating that the spawned process can run
 * on any processor. The default value can also be retrieved with a call to
 * posix_spawnattr_getrunmask() using an initialized 'posix_spawnattr_t' object.
 *
 * ex.
 *      a <runmask> == 0x00000005 would indicate that the spawned process is to
 *      be restricted to CPU's 0 and 2
 *
 * Returns:
 *      EOK on success
 *      EINVAL if there are any parameter errors
*/
int posix_spawnattr_getrunmask(const posix_spawnattr_t *__restrict attrp,
                               uint32_t *__restrict runmask_p)
{
    if (!valid_attrp(attrp) || (runmask_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *runmask_p = (_attrp == NULL) ?
                     _default_posix_spawnattr_t.sched.runmask :
                     _attrp->sched.runmask;
        return EOK;
    }
}


#endif  /* _POSIX_SPAWN */
