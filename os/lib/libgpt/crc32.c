/*
 * QRV Operating System — libgpt: CRC32 (IEEE 802.3, reflected).
 *
 * Polynomial 0xEDB88320 (reflected 0x04C11DB7).  Initial value and
 * final XOR are both 0xFFFFFFFF.  This is the CRC variant used by
 * Ethernet, zlib, PNG, and by GPT for both header and entry-array
 * checksums.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <libgpt.h>

static uint32_t crc_table[256];
static int      crc_table_ready;

static void build_table(void)
{
    for (unsigned i = 0; i < 256; i++) {
        uint32_t c = i;
        for (unsigned k = 0; k < 8; k++)
            c = (c & 1) ? (0xEDB88320 ^ (c >> 1)) : (c >> 1);
        crc_table[i] = c;
    }
    crc_table_ready = 1;
}

uint32_t gpt_crc32(const void *buf, size_t len)
{
    const uint8_t *p = buf;
    uint32_t c = 0xFFFFFFFFu;

    if (!crc_table_ready)
        build_table();

    while (len--)
        c = crc_table[(c ^ *p++) & 0xff] ^ (c >> 8);

    return c ^ 0xFFFFFFFFu;
}
