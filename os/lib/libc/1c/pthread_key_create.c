/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <pthread.h>
#include "pthread_key.h"

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
    int ret;
    pthread_key_t k;

    if ((ret = pthread_mutex_lock(&_key_mutex)) != EOK) {
        return ret;
    }
    // allocate destructor table
    if (!_key_destructor) {
        if (!(_key_destructor = malloc(sizeof *_key_destructor * PTHREAD_KEYS_MAX))) {
            pthread_mutex_unlock(&_key_mutex);
            return ENOMEM;
        }
        for (int _i = 0; _i < PTHREAD_KEYS_MAX; _i++)
            _key_destructor[_i] = _KEY_NONE;
    }
    // is destructor valid?
    if (destructor == _KEY_NONE) {
        pthread_mutex_unlock(&_key_mutex);
        return EINVAL;
    }
    // are there enough keys?
    if (_key_count >= PTHREAD_KEYS_MAX) {
        pthread_mutex_unlock(&_key_mutex);
        return EAGAIN;
    }
    // find first free key
    for (k = 0; k < PTHREAD_KEYS_MAX; k++) {
        if (_key_destructor[k] == _KEY_NONE) {
            break;
        }
    }

    // this should never happen!
    if (k >= PTHREAD_KEYS_MAX) {
        pthread_mutex_unlock(&_key_mutex);
        return EAGAIN;
    }

    _key_destructor[k] = destructor;
    *key = k;
    _key_count++;

    pthread_mutex_unlock(&_key_mutex);
    return EOK;
}
