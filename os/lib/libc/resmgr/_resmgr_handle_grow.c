/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <pthread.h>
#include <errno.h>
#include <pthread.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int _resmgr_handle_grow(unsigned min);

#if (defined(__GNUC__) || defined(__INTEL_COMPILER)) && !defined(__MIPS__)
int resmgr_handle_grow(unsigned min) __attribute__ ((alias("_resmgr_handle_grow")));
#else
int resmgr_handle_grow(unsigned min) {
    return _resmgr_handle_grow(min);
}
#endif

int _resmgr_handle_grow(unsigned min) {
    struct _resmgr_handle_entry         *p;

    if(_mutex_lock(&_resmgr_io_table.mutex) != EOK) {
        return -1;
    }
    _resmgr_io_table.min = min;
    while(_resmgr_io_table.total < min) {
        if((p = malloc(sizeof *p))) {
            p->next = _resmgr_io_table.free_list;
            _resmgr_io_table.free_list = p;
            _resmgr_io_table.total++;
            _resmgr_io_table.free++;
        } else {
            break;
        }
    }
    _mutex_unlock(&_resmgr_io_table.mutex);
    return (int)_resmgr_io_table.free;
}
