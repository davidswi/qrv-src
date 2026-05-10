/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 *
 * Sleepon functions specific to the iofunc layer.
 */

#include <pthread.h>
#include "sleepon.h"

struct _sleepon_handle _iofunc_sleepon_default = {
    PTHREAD_MUTEX_INITIALIZER, NULL, NULL, 0, 1
};
