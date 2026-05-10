/*
 * mkasmoff.h — macros for generating assembly offset definitions
 *
 * Used by asmoff.c: COMMENT() produces comment strings, VALUE()
 * produces named constants.  The compiled asmoff.o is then processed
 * by host_tools/mkasmoff to extract the values and generate an
 * assembler include file (.inc or .h).
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _MKASMOFF_H_
#define _MKASMOFF_H_

/* These extra macros are needed for token pasting — trust the ANSI committee. */
#define _MKASMOFF_NAME(pref, line, suff) pref##line##suff
#define MKASMOFF_NAME(pref, line, suff)  _MKASMOFF_NAME(pref, line, suff)

#define COMMENT_SUFFIX _
#define COMMENT(comm) \
    char MKASMOFF_NAME(comment, __LINE__, COMMENT_SUFFIX)[] = comm

#define VALUE(name, val) \
    unsigned long MKASMOFF_NAME(value, __LINE__, ____##name) = (unsigned long)(val)

#endif
