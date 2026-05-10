/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0 (non-commercial/academic use).
 *
 * Adapted for QRV-OS.
 */

#include <unistd.h>
#include <time.h>
#include <sys/qrv_core.h>
#include <inttypes.h>

unsigned sleep(unsigned seconds)
{
    uint64_t it, ot;

    it = seconds * (uint64_t)1000000000;
    (void)TimerTimeout(CLOCK_REALTIME, QRV_TIMEOUT_NANOSLEEP, NULL, &it, &ot);
    return (unsigned)(ot / (uint64_t)1000000000);
}
