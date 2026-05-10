/*
 * QRV Operating System — System Logger (client)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007, 2008 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <pthread.h>
#include <sys/qrv_core.h>
#include <sys/slog.h>


// Moved the slog*() data variables into their own file so that
// we only get one copy of them, no matter how many versions of 
// the slog functions are in various shared objects. The slog functions
// are only in the libc.a file to keep the size of libc.so down.
// This slogdata.c file however, _is_ included in libc.so.

//
// This is almost magic. Every process has a connection open to
// ProcNto which "just exists". It does not need to be opened.
// It is used for a variety of special purposes. If you send
// a xxx message to Proc it will attempt to open "/dev/slog"
// and send that message on as a simple _IO_WRITE. In effect
// it acts as a relay. Why is this good? It means every server
// which uses slogger (and most will) need not keep a separate fd
// open to the slogger manager. It also allows you to stop and
// start a new slogger manager and all clients will be redirected
// to the new one automatically.
// If an app wants to go direct it can do a
//
//   _slogfd = open("/dev/slog", O_WRONLY);
//
// which will override.
//
//
int _slogfd = SYSMGR_COID;
pthread_mutex_t __slog_mux = PTHREAD_MUTEX_INITIALIZER;
