/**
 * \file sys/types.h
 *
 * System types definitions.
 *
 * \author Yuri Zaporozhets <r_tty@yahoo.co.uk>
 * \license GNU GPL 2.0
 */

#ifndef _SYS_TYPES_H

#include <sys/cdefs.h>
#include <sys/platform.h>

#include <sys/_offsettypes.h>
#include <sys/_idtypes.h>
#include <sys/_sizetypes.h>
#include <sys/_filetypes.h>
#include <sys/_multibytetypes.h>
#include <sys/_clocktypes.h>
#include <sys/_timetypes.h>
#include <sys/_clocktypes.h>
#include <sys/_pthreadtypes.h>
#include <sys/_signaltypes.h>

/* Device number decomposition (QNX-compatible layout) */
#define minor(device)               ((int)((device) & 0x3ff))
#define major(device)               ((int)(((device) >> 10) & 0x3f))
#define makedev(node, major, minor) ((dev_t)(((node) << 16) | ((major) << 10) | (minor)))

#endif
