/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <malloc.h>
#include <pthread.h>
#include <sys/resmgr.h>
#include "resmgr.h"

static pthread_once_t   _resmgr_key_once =  PTHREAD_ONCE_INIT;

static void key_once_func(void) {
    (void)pthread_key_create(&_resmgr_thread_key, NULL);
}

struct link *_resmgr_link_alloc(void) {
    register struct link                *p, **pp;
    register int                        id;

    /*
     We do the key initialization here for a couple of reasons.
     First it is a low bandwidth call, so we don't waste our
     time checking that it has been called before.
     Second it is called by the name attach functions of both
     the dispatch library and the historical resmgr code so
     we only do this if the client is attaching a name.
    */
    pthread_once(&_resmgr_key_once, key_once_func);

    _mutex_lock(&_resmgr_io_table.mutex);
    for(id = 0, pp = &_resmgr_link_list; (p = *pp) && p->id == id; pp = &p->next, id++) {
        /* nothing to do */
    }
    if(!(p = calloc(sizeof *p, 1))) {
        _mutex_unlock(&_resmgr_io_table.mutex);
        return 0;
    }
    p->id = id;
    p->link_id = -1;
    p->flags = _RESMGR_LINK_HALFOPEN;
    p->next = *pp;
    *pp = p;
    _mutex_unlock(&_resmgr_io_table.mutex);
    return p;
}
