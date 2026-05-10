/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <inttypes.h>
#include <time.h>

#undef nsec2timespec
void (nsec2timespec) (struct timespec * timespec, uint64_t nsec) {
    timespec->tv_sec = (time_t) (nsec / (uint64_t) 1000000000);
    timespec->tv_nsec = (long) (nsec % (uint64_t) 1000000000);
}
