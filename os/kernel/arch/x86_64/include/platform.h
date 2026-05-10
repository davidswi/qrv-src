/**
 * \file x86_64/platform.h
 *
 * Platform definitions for x86-64.
 */

#ifndef _X86_64_PLATFORM_H
#define _X86_64_PLATFORM_H

#define __X86_64__
#define _FILE_OFFSET_BITS 64
#define _PADDR_BITS       64

#define __JMPBUFSIZE 16
typedef unsigned long __jmpbufalign;

int cpuid(void);

#define ARCH_MACHINE_STRING "x86-64"

#define packedstruct struct __attribute__((packed))

#endif
