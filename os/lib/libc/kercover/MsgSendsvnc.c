/*
 * MsgSendsvnc — send-receive with no channel verify (stub).
 *
 * In the real QNX kernel, this is a syscall variant that skips
 * channel verification. For now, stub that returns -1 (ENOSYS).
 */

#include <errno.h>
#include <sys/iomsg.h>

int MsgSendsvnc(int coid, const void *smsg, size_t sbytes,
                const struct iovec *riov, int rparts)
{
    (void)coid; (void)smsg; (void)sbytes; (void)riov; (void)rparts;
    return -1;
}
