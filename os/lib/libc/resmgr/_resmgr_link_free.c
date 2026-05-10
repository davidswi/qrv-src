/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int _resmgr_link_free(int id, unsigned flags) {
    register struct link                *p, **pp;

    _mutex_lock(&_resmgr_io_table.mutex);
    for(pp = &_resmgr_link_list; (p = *pp); pp = &p->next) {
        if(p->id == id) {
            if(p->link_id != -1) {
                close(p->link_id);
                p->link_id = -1;
            }
            if(!(flags & _RESMGR_DETACH_PATHNAME)) {
                *pp = p->next;
                free(p);
            }
            _mutex_unlock(&_resmgr_io_table.mutex);
            return 0;
        }
    }
    errno = EINVAL;
    _mutex_unlock(&_resmgr_io_table.mutex);
    return -1;
}
