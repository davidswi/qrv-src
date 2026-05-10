/*
 * delay — sleep for a number of milliseconds
 *
 * QNX-compatible wrapper around clock_nanosleep.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <unistd.h>
#include <time.h>

unsigned delay(unsigned msec)
{
    struct timespec tim;

    tim.tv_sec = msec / 1000;
    tim.tv_nsec = 1000000L * (msec % 1000);
    (void) nanosleep(&tim, &tim);

    return (unsigned) (tim.tv_sec * 1000 + tim.tv_nsec / 1000000);
}
