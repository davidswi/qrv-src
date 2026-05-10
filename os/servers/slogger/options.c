/*
 * QRV Operating System — System Logger (slogger)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "externs.h"


void options(int argc, char *argv[])
{
    int opt;
    char *cp;

    // Setup defaults
    NumInts = 4096;             // Works out to a 16K buffer
    LogFsize = 0;               // Default is to grow and grow...
    FilterLog = _SLOG_DEBUG1;   // Log everything
    LogFflags = 0;              // Default no flags set

    while ((opt = getopt(argc, argv, "cf:l:s:tv")) != -1) {
        switch (opt) {
        case 't':              /* Tee all text events to stdout */
            TeeStdout = 1;
            break;
        case 'c':              /* Commit modifications as per O_SYNC */
            LogFflags |= LOGF_FLAG_OSYNC;
            break;
        case 'f':
            FilterLog = atoi(optarg);   // Not coded yet
            break;

        case 'l':
            LogFname = optarg;
            if ((cp = strchr(LogFname, ','))) {
                LogFsize = atoi(cp + 1) * 1024;
                cp[0] = '\0';
            }
            break;

        case 's':
            NumInts = atoi(optarg) * (1024 / 4);
            if (NumInts < 1024)
                NumInts = 1024;
            break;

        case 'v':
            ++Verbose;
            break;

        default:
            exit(EXIT_FAILURE);
        }
    }
}
