/* SPDX-License-Identifier: Apache-2.0 */
/*
 * POSIX identity functions.
 *
 * Mirror the openqnx pattern (lib/c/1/getuid.c et al): the cred-getters
 * call the ConnectClientInfo kercall with scoid=-1, which returns the
 * calling process's own _client_info — including its _cred_info.  Using
 * a kercall (ecall, dispatched through the kernel) instead of MsgSendnc
 * to procmgr means the same code works from any process, including
 * taskman itself: there is no recursive self-message, so no special
 * case is needed.
 *
 * getpid()/getpgrp()/setsid() still read __pid out of TLS — that field
 * is set at thread creation by thread_waaa(), which is the openqnx
 * convention.
 */

#include <unistd.h>
#include <sys/qrv_core.h>
#include <sys/storage.h>

pid_t getpid(void)
{
    return __tls()->__pid;
}

uid_t getuid(void)
{
    struct _client_info info;

    if (ConnectClientInfo(-1, &info, 0) == -1)
        return 0;
    return info.cred.ruid;
}

uid_t geteuid(void)
{
    struct _client_info info;

    if (ConnectClientInfo(-1, &info, 0) == -1)
        return 0;
    return info.cred.euid;
}

gid_t getgid(void)
{
    struct _client_info info;

    if (ConnectClientInfo(-1, &info, 0) == -1)
        return 0;
    return info.cred.rgid;
}

gid_t getegid(void)
{
    struct _client_info info;

    if (ConnectClientInfo(-1, &info, 0) == -1)
        return 0;
    return info.cred.egid;
}

pid_t getpgrp(void)
{
    return getpid();
}

/* NYI: setsid() stub — assumes taskman is session leader */
pid_t setsid(void)
{
    return __tls()->__pid;
}
