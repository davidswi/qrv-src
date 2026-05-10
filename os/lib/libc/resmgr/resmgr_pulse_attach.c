/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <errno.h>
#include <pthread.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int resmgr_pulse_attach(int code,
        void (*func)(resmgr_context_t *ctp, int code, union sigval value, void *handle),
        void *handle) {
    register struct pulse_func          *p, **pp;

    _mutex_lock(&_resmgr_io_table.mutex);
    if(code == _RESMGR_PULSE_ALLOC) {
        code = _PULSE_CODE_MINAVAIL;
        for(pp = &_resmgr_pulse_list; (p = *pp) && code <= _PULSE_CODE_MAXAVAIL &&
                p->code <= code; pp = &p->next) {
            if(p->code == code) {
                code++;
            }
        }
        if(code > _PULSE_CODE_MAXAVAIL) {
            errno = EAGAIN;
            _mutex_unlock(&_resmgr_io_table.mutex);
            return -1;
        }
    } else if(code >= SCHAR_MIN && code <= SCHAR_MAX) {
        for(pp = &_resmgr_pulse_list; (p = *pp) && code > p->code; pp = &p->next) {
            /* nothing to do */
        }
        if(p && (p->code == code)) {
            errno = EINVAL;
            _mutex_unlock(&_resmgr_io_table.mutex);
            return -1;
        }
    } else {
        errno = EINVAL;
        _mutex_unlock(&_resmgr_io_table.mutex);
        return -1;
    }
    if(!(p = calloc(sizeof *p, 1))) {
        errno = ENOMEM;
        _mutex_unlock(&_resmgr_io_table.mutex);
        return -1;
    }
    p->next = *pp;
    *pp = p;
    p->code = code;
    p->func = func;
    p->handle = handle;
    _mutex_unlock(&_resmgr_io_table.mutex);
    return code;
}
