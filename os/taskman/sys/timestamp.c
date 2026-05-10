/*
 * Build timestamp and version string for taskman.
 *
 * This is automatically recompiled on each link to provide
 * an up-to-date build timestamp.
 */

#include <sys/qrv_core.h>

const char timestamp[] = __DATE__ " " __TIME__;

/*
 * QRV_VERSION encodes (major << 16 | minor << 8 | patch).
 * Extract each component and format as "major.minor" or "major.minor.patch".
 */
#define _V_MAJOR ((QRV_VERSION >> 16) & 0xFF)
#define _V_MINOR ((QRV_VERSION >> 8) & 0xFF)
#define _V_PATCH (QRV_VERSION & 0xFF)

/* Use QRV_VERSION_STRING directly — it's the canonical version string */
const char os_version_string[] = QRV_VERSION_STRING;
