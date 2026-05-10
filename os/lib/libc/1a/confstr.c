/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/qrv_core.h>
#include <sys/procmgr.h>
#include <sys/conf.h>
#include <sys/sysmsg.h>
#include <sys/sysmgr.h>
#include <inttypes.h>

static int _confstr_get(int name, long *value, char *str);

static long _confstr_table[] = {
    _CONF_LINK_FCN, (intptr_t)_confstr_get
};

static int
_confstr_get(int name, long *value, char *str)
{
    sys_conf_t  msg;
    iov_t       iov[2];

    msg.i.type = _SYS_CONF;
    msg.i.subtype = _SYS_SUB_GET;
    msg.i.cmd = _CONF_STR;
    msg.i.name = name;
    msg.i.value = *value;
    SETIOV(iov + 0, &msg.o, sizeof msg.o);
    SETIOV(iov + 1, str, *value);
    if (MsgSendvnc_r(SYSMGR_COID, (iov_t *)&msg.i, -(ssize_t)sizeof msg.i,
                     iov, 2)) {
        return -1;
    }

    *value = msg.o.value;
    return msg.o.match;
}

static pthread_mutex_t      _confstr_list_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned             _confstr_cache_enabled = 0;
static volatile unsigned    _confstr_list_invalid = 1;
long                        *_confstr_list;

size_t
confstr(int name, char *buff, size_t len)
{
    long    size = (long)len;
    int     err;

    if (name & _CS_SET) {
        if (buff && len == 0) {
            return (size_t)sysmgr_confstr_set(_CONF_STICKY,
                name & ~_CS_SET, buff) + 1;
        }
        errno = EINVAL;
        return 0;
    }

    if ((err = pthread_mutex_lock(&_confstr_list_mutex)) != EOK) {
        errno = err;
        return 0;
    }

    do {
        if (_confstr_list != NULL && _confstr_list_invalid) {
            free(_confstr_list);
            _confstr_list = NULL;
            _confstr_list_invalid = 0;
        } else if (_confstr_list != NULL &&
                   _conf_get(_confstr_list, name, &size, buff) != -1) {
            pthread_mutex_unlock(&_confstr_list_mutex);
            if (buff && len && (size_t)size >= len)
                buff[len - 1] = '\0';
            return (size_t)size;
        }
        if (_conf_get(_confstr_table, name, &size, buff) == -1) {
            size = 0;
            break;
        } else if (buff != NULL && _confstr_cache_enabled) {
            (void)_conf_set(&_confstr_list, _CONF_STR, name, size, buff);
        } else {
            break;
        }
    } while (_confstr_list_invalid);

    pthread_mutex_unlock(&_confstr_list_mutex);

    if (buff && len && (size_t)size >= len)
        buff[len - 1] = '\0';
    return (size_t)size;
}
