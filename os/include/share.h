/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */



/*
 *  share.h     Define file sharing modes for sopen()
 *

 */

#define SH_COMPAT   0x00        /* compatibility mode   */
#define SH_DENYRW   0x10        /* deny read/write mode */
#define SH_DENYWR   0x20        /* deny write mode      */
#define SH_DENYRD   0x30        /* deny read mode       */
#define SH_DENYNO   0x40        /* deny none mode       */

#define SH_MASK     0x70        /* mask for standard share modes    */

#define SH_DOS      0x01        /* DOS-like interpretation of open, locks, etc. */

#include <sys/cdefs.h>
__BEGIN_DECLS
extern int sopen(const char *__path, int __oflag, int __share, ...);
__END_DECLS
