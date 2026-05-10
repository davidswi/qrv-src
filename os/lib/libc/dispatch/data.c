/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/dispatch.h>
#include "dispatch.h"

static dispatch_t dispatch = {
    0
};

dispatch_t *dispatch_default = &dispatch;

static thread_pool_attr_t thread_pool_attr = {
    &dispatch,
};

thread_pool_attr_t *thread_pool_attr_default = &thread_pool_attr;
