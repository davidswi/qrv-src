/**
 * \file x86_64/cpu_inline.h
 *
 * CPU inline functions for x86-64.
 */

#ifndef _X86_64_CPUINLINE_H
#define _X86_64_CPUINLINE_H

#include <inttypes.h>
#include <sys/spinlock.h>

#define __cpu_membarrier() ({ __asm__ __volatile__ ("mfence" ::: "memory"); })

#define cpu_halt() do { __asm__ __volatile__("hlt" ::: "memory"); } while (0)

static inline uint64_t r_sp(void)
{
    uint64_t x;
    __asm__ __volatile__("movq %%rsp, %0" : "=r" (x));
    return x;
}

static inline void InterruptEnable(void)
{
    __asm__ __volatile__("sti" ::: "memory");
}

static inline void InterruptDisable(void)
{
    __asm__ __volatile__("cli" ::: "memory");
}

static inline void InterruptLock(struct intrspin *__spin)
{
    InterruptDisable();
#if CONFIG_PROCESSORS_MAX > 1
    while (__atomic_test_and_set(&__spin->value, __ATOMIC_ACQUIRE))
        __asm__ __volatile__("pause" ::: "memory");
#else
    __spin->value = 1;
#endif
}

static inline void InterruptUnlock(struct intrspin *__spin)
{
    __atomic_clear(&__spin->value, __ATOMIC_RELEASE);
    InterruptEnable();
}

static inline void DebugBreak(void)
{
    __asm__ __volatile__("int3");
}

static inline void DebugKDBreak(void)
{
    __asm__ __volatile__("int3");
}

static inline uint64_t rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ __volatile__("rdtsc" : "=a" (lo), "=d" (hi));
    return ((uint64_t)hi << 32) | lo;
}

#endif
