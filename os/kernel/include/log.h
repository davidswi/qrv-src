/*
 * kernel/log.h — kernel logging macros and kprintf prototypes.
 *
 * Provides LOGF_E/W/I/D/T macros for structured logging at different
 * verbosity levels.  Safe to include from kernel, taskman, and libc.
 *
 * E/W/I always print.  D prints with -v (kopt.loglevel >= 1).
 * T prints with -vv (kopt.loglevel >= 2).
 *
 * kopt.loglevel is set by '-v' options in common_options.c.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _KERNEL_LOG_H_INCLUDED
#define _KERNEL_LOG_H_INCLUDED

#include <stddef.h>
#include <stdarg.h>
#include <options.h>

#ifndef STRINGIZE
#define STRINGIZE_(x)   #x
#define STRINGIZE(x)    STRINGIZE_(x)
#endif

/*
 * kprintf family — authoritative prototypes (defined in kernel/kprintf.c).
 */
int kprintf(const char *fmt, ...);
void kprintf_raw(const char *buf, size_t len);
int kdprintf(const char *fmt, ...);
int ksprintf(char *buffer, const char *fmt, ...);
int ksnprintf(char *buffer, size_t len, const char *fmt, ...);
size_t kvsnprintf(char *buf, size_t buflen, const char *fmt, va_list ap);
void dbug_display(const char *buffer, size_t len);
void scrn_display(const char *buffer, size_t len);
int scrn_poll_key(void);
void strscrn_display(const char *buffer);

/*
 * crash_halt(fmt, ...) — print message and halt (defined in kprintf.c).
 *
 * crash() with no args expands to crash_halt with file:line.
 * crash("fmt", ...) forwards arguments to crash_halt (used by startup).
 */
void crash_halt(const char *fmt, ...);
#define crash(...) crash_halt("CRASH: " __FILE__ ":" STRINGIZE(__LINE__) \
    __VA_OPT__(" — ") __VA_ARGS__)

/*
 * DBGOUT — throwaway debug-only kprintf. Compiled out with NDEBUG.
 * Use LOGF_D/LOGF_T for permanent instrumentation.
 */
#ifndef NDEBUG
#define DBGOUT(fmt, ...)    LOGF_T(fmt, ##__VA_ARGS__)
#else
#define DBGOUT(fmt, ...)    ((void)0)
#endif

/* Structured logging macros */
#define LOGF_E(fmt, ...)  kprintf("ERROR: " fmt, ##__VA_ARGS__)
#define LOGF_W(fmt, ...)  kprintf("WARNING: " fmt, ##__VA_ARGS__)
#define LOGF_I(fmt, ...)  kprintf(fmt, ##__VA_ARGS__)
#define LOGF_D(fmt, ...)  do { if (kopt.loglevel >= 1) kprintf(fmt, ##__VA_ARGS__); } while(0)
#define LOGF_T(fmt, ...)  do { if (kopt.loglevel >= 2) kprintf(fmt, ##__VA_ARGS__); } while(0)

/* ultra_verbose — alias for LOGF_T */
#define ultra_verbose(x...) LOGF_T(x)

/* Legacy aliases — prefer LOGF_* in new code */
#define pr_debug(x...) LOGF_D(x)
#define pr_info(x...)  LOGF_I(x)
#define pr_warn(x...)  LOGF_W(x)
#define pr_err(x...)   LOGF_E(x)
#define pr_alert(x...) kprintf("ALERT: "    x)
#define pr_crit(x...)  kprintf("CRITICAL: " x)

#endif /* _KERNEL_LOG_H_INCLUDED */
