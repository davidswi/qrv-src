/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>     // determines whether _POSIX_SPAWN is defined or not
#ifdef _POSIX_SPAWN

#include "posix_spawnattr.h"


/*******************************************************************************
 * get/setsigdfault
 *
 * behaviour as per POSIX
 *
 * Returns:
 *      EOK on success
 *      EINVAL for any invalid parameter
*/
int posix_spawnattr_getsigdefault(const posix_spawnattr_t *__restrict attrp,
                                  sigset_t *__restrict sigset_p)
{
    if (!valid_attrp(attrp) || (sigset_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *sigset_p = (_attrp == NULL) ?
                    _default_posix_spawnattr_t.sig.dflt :
                    _attrp->sig.dflt;
        return EOK;
    }
}

/*******************************************************************************
 * get/setsigmask
 *
 * behaviour as per POSIX
 *
 * Returns:
 *      EOK on success
 *      EINVAL for any invalid parameter
*/
int posix_spawnattr_getsigmask(const posix_spawnattr_t *__restrict attrp,
                               sigset_t *__restrict sigset_p)
{
    if (!valid_attrp(attrp) || (sigset_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *sigset_p = (_attrp == NULL) ?
                    _default_posix_spawnattr_t.sig.mask :
                    _attrp->sig.mask;
        return EOK;
    }
}

/*
 * =============================================================================
 *
 *              The following are QNX posix_spawnattr_t extensions
 *
 * =============================================================================
*/

/*******************************************************************************
 * get/setsigignore
 *
 * Retrieve/specify the set of signals that will/should be ignored by the spawned
 * process.
 *
 * Note that this setting only takes effect if the POSIX_SPAWN_SETSIGIGN flag
 * is set.
 * The default value can be retrieved with a call to posix_spawnattr_getsigignore()
 * using an initialized 'posix_spawnattr_t' object.
 *
 * Returns:
 *      EOK on success
 *      EINVAL if there are any parameter errors
*/
int posix_spawnattr_getsigignore(const posix_spawnattr_t *__restrict attrp,
                                 sigset_t *__restrict sigset_p)
{
    if (!valid_attrp(attrp) || (sigset_p == NULL)) {
        return EINVAL;
    } else {
        _posix_spawnattr_t *_attrp = GET_ATTRP(attrp);
        *sigset_p = (_attrp == NULL) ?
                    _default_posix_spawnattr_t.sig.ignore :
                    _attrp->sig.ignore;
        return EOK;
    }
}


#endif  /* _POSIX_SPAWN */
