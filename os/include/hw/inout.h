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
 *  hw/inout.h
 *

 *
 */
#ifndef _HW_INOUT_INCLUDED
#define _HW_INOUT_INCLUDED

#ifndef _GULLIVER_H_INCLUDED
#include <gulliver.h>
#endif

#include <arch/cpuinline.h>
#include <arch/inout.h>

#ifndef mem_barrier
#define mem_barrier() __cpu_membarrier()
#endif

#ifndef inle16
#define inle16(__port)             (ENDIAN_LE16(in16((__port))))
#endif
#ifndef inle32
#define inle32(__port)             (ENDIAN_LE32(in32((__port))))
#endif
#ifndef inbe16
#define inbe16(__port)             (ENDIAN_BE16(in16((__port))))
#endif
#ifndef inbe32
#define inbe32(__port)             (ENDIAN_BE32(in32((__port))))
#endif
#ifndef outle16
#define outle16(__port, __val)     (out16((__port), ENDIAN_LE16((__val))))
#endif
#ifndef outle32
#define outle32(__port, __val)     (out32((__port), ENDIAN_LE32((__val))))
#endif
#ifndef outbe16
#define outbe16(__port, __val)     (out16((__port), ENDIAN_BE16((__val))))
#endif
#ifndef outbe32
#define outbe32(__port, __val)     (out32((__port), ENDIAN_BE32((__val))))
#endif

#endif
