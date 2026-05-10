/*
 * QRV Operating System — System Logger (slogger)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#ifdef HDR
#define EXT extern
#else
#define EXT
#endif


#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/dispatch.h>
#include <sys/procmgr.h>
#include <sys/pathmgr.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/slog.h>
#include "struct.h"
#include "proto.h"


EXT int Verbose;                // Be noisy
EXT int NumInts;                // Number ints in a buffer
EXT int LogFflags;              // Logfile flags
EXT int LogFsize;               // Maxsize of logfile
EXT char *LogFname;             // Name of logfile
EXT int FilterLog;              // Severity filter for logging
EXT int TeeStdout;              // Echo text events to stdout (-t)
EXT struct slogdev SlogDev;     // The slog dev data
