/*
 * Copyright (c) 1997 John D. Polstra. All rights reserved.
 * SPDX-License-Identifier: BSD-2-Clause
 * Adapted for QRV-OS.
 */

#ifndef _ELF_HINTS_H_
#define _ELF_HINTS_H_

#include <stdint.h>

struct elfhints_hdr {
    uint32_t magic;
    uint32_t version;
    uint32_t strtab;
    uint32_t strsize;
    uint32_t dirlist;
    uint32_t dirlistlen;
    uint32_t spare[26];
};

#define ELFHINTS_MAGIC  0x746e6845

#define _PATH_ELF_HINTS "/etc/ld-qrv.so.hints"

#endif
