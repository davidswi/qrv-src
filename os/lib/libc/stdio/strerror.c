/*
 * strerror — map error number to string.
 *
 * Uses sys_errlist[] from errno.h.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

/*
 * Minimal error table — covers the most common POSIX errors.
 * Entries with NULL will fall through to "Unknown error".
 */
static const char *const _errlist[] = {
    [0]       = "Success",
    [EPERM]   = "Operation not permitted",
    [ENOENT]  = "No such file or directory",
    [ESRCH]   = "No such process",
    [EINTR]   = "Interrupted system call",
    [EIO]     = "Input/output error",
    [ENXIO]   = "No such device or address",
    [E2BIG]   = "Argument list too long",
    [ENOEXEC] = "Exec format error",
    [EBADF]   = "Bad file descriptor",
    [ECHILD]  = "No child processes",
    [EAGAIN]  = "Resource temporarily unavailable",
    [ENOMEM]  = "Cannot allocate memory",
    [EACCES]  = "Permission denied",
    [EFAULT]  = "Bad address",
    [ENOTBLK] = "Block device required",
    [EBUSY]   = "Device or resource busy",
    [EEXIST]  = "File exists",
    [EXDEV]   = "Invalid cross-device link",
    [ENODEV]  = "No such device",
    [ENOTDIR] = "Not a directory",
    [EISDIR]  = "Is a directory",
    [EINVAL]  = "Invalid argument",
    [ENFILE]  = "Too many open files in system",
    [EMFILE]  = "Too many open files",
    [ENOTTY]  = "Inappropriate ioctl for device",
    [EFBIG]   = "File too large",
    [ENOSPC]  = "No space left on device",
    [ESPIPE]  = "Illegal seek",
    [EROFS]   = "Read-only file system",
    [EMLINK]  = "Too many links",
    [EPIPE]   = "Broken pipe",
    [EDOM]    = "Numerical argument out of domain",
    [ERANGE]  = "Numerical result out of range",
    [ENOSYS]  = "Function not implemented",
    [ENOTEMPTY] = "Directory not empty",
    [ENAMETOOLONG] = "File name too long",
};

const char *const sys_errlist[] = {
    [0 ... (sizeof(_errlist) / sizeof(_errlist[0]) - 1)] = NULL
};

const int sys_nerr = sizeof(_errlist) / sizeof(_errlist[0]);

static char _unknown_buf[32];

char *
strerror(int err)
{
    if (err >= 0 && err < (int)(sizeof(_errlist) / sizeof(_errlist[0])) &&
        _errlist[err] != NULL)
        return (char *)_errlist[err];

    /* Format unknown error */
    snprintf(_unknown_buf, sizeof(_unknown_buf), "Unknown error %d", err);
    return _unknown_buf;
}
