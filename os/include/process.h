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
 *  process.h   Process spawning and related routines
 *
 *  Included from unistd.h so must be POSIX complient
 *

 */
#ifndef _PROCESS_H_INCLUDED
#define _PROCESS_H_INCLUDED

#include <sys/types.h>

__BEGIN_DECLS
#if defined(__EXT_POSIX1_198808)
void _exit(int __status) __attribute__((__noreturn__));
extern int execl(const char *__path, const char *__arg0, ...);
extern int execle(const char *__path, const char *__arg0, ...);
extern int execlp(const char *__file, const char *__arg0, ...);
extern int execv(const char *__path, char *const __argv[]);
extern int execve(const char *__path, char *const __argv[], char *const __envp[]);
extern int execvp(const char *__file, char *const __argv[]);
extern pid_t fork(void);
extern pid_t getpgrp(void);
extern pid_t getpid(void);
extern pid_t getppid(void);
extern int setpgid(pid_t __pid, pid_t __pgroupid);
#endif

#if defined(__EXT_XOPEN_EX)
extern pid_t vfork(void);
#endif

#if defined(__EXT_POSIX1_199506)
extern int pthread_atfork(void (*__prepare)(void), void (*__parent)(void), void (*__child)(void));
#endif

/*
 *  Prototypes for non-POSIX functions
 */

#if defined(__EXT_QNX)
void __exit(int __status) __attribute__((__noreturn__));
extern int execlpe(const char *__file, const char *__arg0, ...);
extern int execvpe(const char *__file, char *const __argv[], char *const __envp[]);
extern int gettid(void);
extern char *_cmdname(char *__name);
extern int _cmdfd(void);

extern int spawnl(int __mode, const char *__path, const char *__arg0, ...);
extern int spawnle(int __mode, const char *__path, const char *__arg0, ...);
extern int spawnlp(int __mode, const char *__path, const char *__arg0, ...);
extern int spawnlpe(int __mode, const char *__path, const char *__arg0, ...);
extern int spawnv(int __mode, const char *__path, char *const __argv[]);
extern int spawnve(int __mode, const char *__path, char *const __argv[], char *const __envp[]);
extern int spawnvp(int __mode, const char *__path, char *const __argv[]);
extern int spawnvpe(int __mode, const char *__path, char *const __argv[], char *const __envp[]);
#endif

__END_DECLS
#endif
