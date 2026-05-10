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
 *  x86/cpuinline.h
 *
 *
 *  All symbols defined through this header file must not pollute the namespace.
 *  i.e. the symbols will start with two underscores or one underscore and
 *  a capital letter.
 */
#ifndef _X86_CPUINLINE_INCLUDED
#define _X86_CPUINLINE_INCLUDED

#if defined(__GNUC__) || defined(__INTEL_COMPILER)
#define __cpu_membarrier() ({ extern unsigned __cpu_flags; if(__cpu_flags & (1 << 15)) __asm__ __volatile__ ("mfence"); else __asm __volatile__("lock; orb $0,0(%esp)"); })
#else
#error Compiler not defined.
#endif

#if defined(__GNUC__) || defined(__INTEL_COMPILER)
#define __CPU_ENDIAN_RET16
#define __cpu_endian_ret16(__x)	(__builtin_constant_p(__x) \
								? ((((__x) >> 8) & 0xFF) | (((__x) & 0xFF) << 8)) \
								: ({_Uint16t __reg; __asm__("xchgb %b0, %h0" : "=q" (__reg) : "0" (__x)); __reg;}))
#define __CPU_ENDIAN_RET32
#define __cpu_endian_ret32(__x)	(__builtin_constant_p(__x) \
								? ((((__x) >> 24) & 0xFF) | (((__x) >> 8) & 0xFF00) | (((__x) & 0xFF00) << 8) | (((__x) & 0xFF) << 24)) \
								: ({_Uint32t __reg = (__x); __asm__("xchgb %b0, %h0\nrorl $16, %0\nxchgb %b0, %h0" : "=q" (__reg) : "0" (__reg)); __reg;}))
#define __CPU_ENDIAN_RET64
#define __cpu_endian_ret64(__x) (__builtin_constant_p(__x) \
								? ((((__x) >> 56) & 0xFF) | (((__x) >> 40) & 0xFF00) | (((__x) >> 24) & 0xFF0000) | (((__x) >>  8) & 0xFF000000) | (((__x) & 0xFF000000) <<  8) | (((__x) & 0xFF0000) << 24) | (((__x) & 0xFF00) << 40) | (((__x) & 0xFF) << 56)) \
								: ({_Uint64t __reg; __asm__("xchgb %b0, %h0\nrorl $16, %0\nxchgb %b0, %h0\nxchg %%eax, %%edx\nxchgb %b0, %h0\nrorl $16, %0\nxchgb %b0, %h0" : "=A" (__reg) : "0" (__x)); __reg;}))
#endif

#define __CPU_UNALIGNED_RET16
#define __cpu_unaligned_ret16(__p) (*(_Uint16t volatile *)(__p))
#define __CPU_UNALIGNED_RET32
#define __cpu_unaligned_ret32(__p) (*(_Uint32t volatile *)(__p))
#define __CPU_UNALIGNED_RET64
#define __cpu_unaligned_ret64(__p) (*(_Uint64t volatile *)(__p))
#define __CPU_UNALIGNED_PUT16
#define __cpu_unaligned_put16(__p, __x) (*(_Uint16t volatile *)(__p) = (__x))
#define __CPU_UNALIGNED_PUT32
#define __cpu_unaligned_put32(__p, __x) (*(_Uint32t volatile *)(__p) = (__x))
#define __CPU_UNALIGNED_PUT64
#define __cpu_unaligned_put64(__p, __x) (*(_Uint64t volatile *)(__p) = (__x))

#define cpu_halt() do { for (;;) __asm__ __volatile__("hlt"); } while (0)

#endif
