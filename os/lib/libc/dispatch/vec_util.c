/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

//#include <sys/dispatch.h>
#include <malloc.h>
#include <sys/dispatch.h>
#include "dispatch.h"

void *_dispatch_vector_find(void *vec, unsigned num)
{
    message_vec_t *vector = vec;
    unsigned i = 0;

    while (i < num) {
        if (!(vector->flags & _VEC_VALID))
            return vector;
        vector++;
        i++;
    }
    return NULL;
}

void _dispatch_vector_free(void *vec, int index)
{
    message_vec_t *vector = vec;

    vector[index].flags &= ~_VEC_VALID;
}

void *_dispatch_vector_grow(void *vec, unsigned newnum)
{

    return realloc(vec, sizeof(message_vec_t) * newnum);
}
