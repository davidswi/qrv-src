/*
 * QRV Operating System — System Logger (slogger)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "externs.h"


int io_unlink(resmgr_context_t *ctp, io_unlink_t *msg, RESMGR_HANDLE_T *handle, void *extra)
{

    // We use this to clear all event buffers. We don't unlink the device.
    // It was convenient to use this function to clear the event buffers
    // so the user could issue a simple command of
    // # rm /dev/slog           - from the shell
    // unlink("/dev/slog")      - from a C program

    slogger_init(&SlogDev);
    check_overrun(&SlogDev, NULL, -1);

    return EOK;
}
