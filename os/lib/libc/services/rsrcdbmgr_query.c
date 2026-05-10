/*
 * QRV Operating System — Resource Database Manager (client)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <unistd.h>
#include <string.h>
#include <sys/qrv_core.h>
#include <sys/rsrcdbmgr.h>
#include <sys/rsrcdbmsg.h>
#include <inttypes.h>

#include <stdio.h>

#define  RSRCDBMGR_REQ_COUNT   (12 << 8)

/*
 This allows you to retreive information from the resource database:
 pid == 0 
	-> Query all free blocks
 pid == -1
	-> Query all used blocks
 pid == -2
	-> Query all free & used blocks
 pid > 0 
	-> Query blocks owned by pid

 If list == NULL || listcnt == 0 
	-> Return the number of blocks which match the criteria

 Otherwise return a maximum of 'listcnt' blocks of data from the offset 
 'start' (0 based) which match the criteria 'name'. 

 [message]
 [name]
*/
int rsrcdbmgr_query_name(rsrc_alloc_t *list, int listcnt, int start, pid_t pid, char *name,
                         unsigned type)
{
    iov_t iovin[1], iovout[2];
    rsrc_cmd_t request;

    if (start < 0 || listcnt < 0) {
        errno = EINVAL;
        return -1;
    }

    request.i.type = RSRCDBMGR_RSRC_CMD;

    if (!list || !listcnt) {    //Interested in the count
        listcnt = start = 0;
        request.i.subtype = RSRCDBMGR_REQ_COUNT;
    } else {                    //Interested in the data
        request.i.subtype = RSRCDBMGR_REQ_QUERY_NAME;
    }
    request.i.subtype |= (type & RSRCDBMGR_TYPE_MASK);

    request.i.pid = (uint32_t)pid;
    request.i.count = (uint32_t)listcnt;
    request.i.index = (uint32_t)start;
    request.i.nbytes = name ? (uint32_t)(strlen(name) + 1) : 0;

    SETIOV(&iovout[0], &request, sizeof(request));
    SETIOV(&iovout[1], name, request.i.nbytes);
    SETIOV(&iovin[0], list, (size_t)listcnt * sizeof(rsrc_alloc_t));

    return MsgSendv(RSRCDBMGR_COID, iovout, 2, iovin, listcnt ? 1 : 0);
}

/*
 We have to support this historical method of access.  It is really
 totally brain-dead, but that is life so we do some work to fake it
 up as much as possible.  Things which we don't map over include:
 - We don't fill in the type field of the flags
*/
int rsrcdbmgr_query(rsrc_alloc_t *list, int listcnt, int start, uint32_t type)
{
    int count, ret;
    pid_t pid;

    pid = (type & RSRCDBMGR_FLAG_USED) ? -1 : 0;

    count = rsrcdbmgr_query_name(NULL, 0, start, pid, NULL, type);
    if (count <= 0 || !list || !listcnt) {
        return count;
    }

    ret = rsrcdbmgr_query_name(list, listcnt, start, pid, NULL, type);

    return (ret != -1) ? count : ret;
}
