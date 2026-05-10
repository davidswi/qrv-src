/*
 * <sys/limits.h> — FreeBSD compat redirect.
 * Several FreeBSD libc sources include <sys/limits.h>; on QRV-OS
 * the definitions live in <limits.h>.
 */
#ifndef _SYS_LIMITS_H
#define _SYS_LIMITS_H
#include <limits.h>
#endif
