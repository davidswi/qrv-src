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
 * get/setstackmax
 *
 * Retrieve/specify the maximum stack size for a spawned process which uses the
 * 'posix_spawnattr_t' object pointed to by <attrp>
 *
 * Note that this setting only takes effect if the POSIX_SPAWN_SETSTACKMAX flag
 * is set. A value of 0 or an unset POSIX_SPAWN_SETSTACKMAX flag indicates no
 * maximum.
 * The default value can be retrieved with a call to posix_spawnattr_getstackmax()
 * using an initialized 'posix_spawnattr_t' object.
 *
 * Returns:
 *      EOK on success
 *      EINVAL if there are any parameter errors
 *
*/
int posix_spawnattr_getstackmax(const posix_spawnattr_t *__restrict attrp,
                                uint32_t *__restrict size_p)
{
    if (!valid_attrp(attrp) || (size_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *size_p = (_attrp == NULL) ?
                  _default_posix_spawnattr_t.stack.max :
                  _attrp->stack.max;
        return EOK;
    }
}


#endif  /* _POSIX_SPAWN */
