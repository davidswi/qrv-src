/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <errno.h>
#include <pthread.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int _iofunc_llist_lock(iofunc_attr_t *attr)
{
    int status;

    if ((status = _sleepon_lock(&_iofunc_sleepon_default)) != EOK) {
        return status;
    }

    while (PTR_ISLOCKED(attr->lock_list)) {
        if ((status = _sleepon_wait(&_iofunc_sleepon_default,
                                    PTR_WCHAN(attr->lock_list), 0)) != EOK
            && status != EINTR) {
            _sleepon_unlock(&_iofunc_sleepon_default);
            return status;
        }
    }

    PTR_LOCK(attr->lock_list);

    return _sleepon_unlock(&_iofunc_sleepon_default);
}

int _iofunc_llist_unlock(iofunc_attr_t *attr)
{
    int status;

    if ((status = _sleepon_lock(&_iofunc_sleepon_default)) != EOK) {
        return status;
    }

    PTR_UNLOCK(attr->lock_list);

    if ((status = _sleepon_signal(&_iofunc_sleepon_default,
                                  PTR_WCHAN(attr->lock_list))) != EOK) {
        _sleepon_unlock(&_iofunc_sleepon_default);
        return status;
    }

    return _sleepon_unlock(&_iofunc_sleepon_default);
}
