/*
 * Stub implementations for network manager functions.
 * QRV-OS is single-node only; networking is not supported.
 */

#include <errno.h>
#include <sys/netmgr.h>

int netmgr_ndtostr(unsigned flags, int nd, char *buf, size_t maxbuf)
{
    errno = ENOSYS;
    return -1;
}

_Uint32t netmgr_remote_nd(_Uint32t remote_nd, _Uint32t local_nd)
{
    return local_nd;
}

int netmgr_strtond(const char *nodename, char **endstr)
{
    return ND_LOCAL_NODE;
}

int __netmgr_send_private(int nd)
{
    return 0;
}
