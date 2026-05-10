/**
 * \file cpio.c
 *
 * CPIO newc format archive parser.
 *
 * Adapted from gRouvr hypervisor CPIO parser.
 * Drops EFI types (UINTN -> size_t).
 *
 * \license SPDX-License-Identifier: BSD-3-Clause
 */

#include <sys/cpio.h>
#include <string.h>

/* CPIO newc header structure (all fields are 8-byte ASCII hex) */
typedef struct {
    char magic[6];
    char ino[8];
    char mode[8];
    char uid[8];
    char gid[8];
    char nlink[8];
    char mtime[8];
    char filesize[8];
    char devmajor[8];
    char devminor[8];
    char rdevmajor[8];
    char rdevminor[8];
    char namesize[8];
    char check[8];
} __attribute__((packed)) cpio_newc_header_t;

/* Parse 8-character hex string to uint32_t */
static uint32_t parse_hex8(const char *hex)
{
    uint32_t val = 0;

    for (int i = 0; i < 8; i++) {
        val <<= 4;
        if (hex[i] >= '0' && hex[i] <= '9')
            val |= (uint32_t)(hex[i] - '0');
        else if (hex[i] >= 'a' && hex[i] <= 'f')
            val |= (uint32_t)(hex[i] - 'a' + 10);
        else if (hex[i] >= 'A' && hex[i] <= 'F')
            val |= (uint32_t)(hex[i] - 'A' + 10);
        else
            return 0;
    }
    return val;
}

/* Align pointer to 4-byte boundary */
static inline const uint8_t *align_4(const uint8_t *ptr)
{
    return (const uint8_t *)(((uintptr_t)ptr + 3) & ~(uintptr_t)3);
}

int cpio_check_valid(const uint8_t *data, size_t size)
{
    if (size < sizeof(cpio_newc_header_t))
        return 0;

    const cpio_newc_header_t *hdr = (const cpio_newc_header_t *)data;
    if (memcmp(hdr->magic, CPIO_NEWC_MAGIC, 6) != 0)
        return 0;

    return 1;
}

void cpio_iterate(const uint8_t *data, size_t size, cpio_callback_t callback,
                  void *user_data)
{
    const uint8_t *ptr = data;
    const uint8_t *end = ptr + size;

    while (ptr < end) {
        if (ptr + sizeof(cpio_newc_header_t) > end)
            break;

        const cpio_newc_header_t *hdr = (const cpio_newc_header_t *)ptr;

        if (memcmp(hdr->magic, CPIO_NEWC_MAGIC, 6) != 0)
            break;

        uint32_t namesize = parse_hex8(hdr->namesize);
        uint32_t filesize = parse_hex8(hdr->filesize);
        uint32_t mode = parse_hex8(hdr->mode);

        ptr += sizeof(cpio_newc_header_t);

        if (ptr + namesize > end)
            break;

        const char *filename = (const char *)ptr;

        ptr += namesize;
        ptr = align_4(ptr);

        /* End of archive marker */
        if (strcmp(filename, "TRAILER!!!") == 0)
            break;

        if (ptr + filesize > end)
            break;

        cpio_file_info_t file_info;
        strncpy(file_info.filename, filename, sizeof(file_info.filename) - 1);
        file_info.filename[sizeof(file_info.filename) - 1] = '\0';
        file_info.filesize = filesize;
        file_info.mode = mode;
        file_info.data = ptr;

        if (callback != NULL)
            callback(&file_info, user_data);

        ptr += filesize;
        ptr = align_4(ptr);
    }
}

/* Internal context for cpio_find_file */
typedef struct {
    const char *target_name;
    cpio_file_info_t *result;
    int found;
} cpio_find_ctx_t;

static void cpio_find_callback(const cpio_file_info_t *file_info, void *user_data)
{
    cpio_find_ctx_t *ctx = (cpio_find_ctx_t *)user_data;

    if (ctx->found)
        return;

    if (strcmp(file_info->filename, ctx->target_name) == 0) {
        *ctx->result = *file_info;
        ctx->found = 1;
    }
}

int cpio_find_file(const uint8_t *data, size_t size, const char *filename,
                   cpio_file_info_t *info)
{
    cpio_find_ctx_t ctx;
    ctx.target_name = filename;
    ctx.result = info;
    ctx.found = 0;

    cpio_iterate(data, size, cpio_find_callback, &ctx);

    return ctx.found;
}

#include <ksymtab.h>
EXPORT_SYMBOL(cpio_check_valid);
EXPORT_SYMBOL(cpio_find_file);
EXPORT_SYMBOL(cpio_iterate);
