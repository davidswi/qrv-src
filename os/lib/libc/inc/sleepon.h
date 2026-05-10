/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 *
 * Internal sleepon handle definition.
 */

#ifndef _QRV_LIBC_SLEEPON_H
#define _QRV_LIBC_SLEEPON_H

#include <pthread.h>

/* Forward declare this */
struct _sleepon_entry;

/*
 * Since we export _sleepon_default to users, the size of
 * this structure can not change within minor shared lib changes.
 */
struct _sleepon_handle {
    pthread_mutex_t         mutex;
    struct _sleepon_entry   *list;
    struct _sleepon_entry   *free;
    unsigned                flags;
    unsigned                inuse;
    int                     reserved[6];
};

#endif /* _QRV_LIBC_SLEEPON_H */
