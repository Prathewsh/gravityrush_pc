// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#include <string.h>

// Read only the public content ID, never package payloads.
// https://github.com/maxton/LibOrbisPkg/blob/master/LibOrbisPkg/PKG/PkgReader.cs
static int package_title(const unsigned char *p, size_t n, char title[10])
{
    if (n < 0x70 || memcmp(p, "\177CNT", 4) || p[0x46] != '-' ||
        memcmp(p + 0x47, "CUSA", 4) || p[0x50] != '_')
        return 0;
    for (int i = 0x4b; i < 0x50; i++)
        if (p[i] < '0' || p[i] > '9')
            return 0;
    memcpy(title, p + 0x47, 9);
    title[9] = 0;
    return 1;
}

static uint32_t le32(const unsigned char *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int matching_sfo(const unsigned char *p, size_t n, const char *title)
{
    if (n < 20 || memcmp(p, "\0PSF", 4))
        return 0;
    size_t keys = le32(p + 8), data = le32(p + 12), count = le32(p + 16);
    if (keys < 20 || keys > data || data > n || count > (keys - 20) / 16)
        return 0;
    int found = 0;
    for (size_t i = 0; i < count; i++) {
        const unsigned char *entry = p + 20 + i * 16;
        size_t key = keys + entry[0] + (entry[1] << 8);
        if (key > data || data - key < 9 || memcmp(p + key, "TITLE_ID", 9))
            continue;
        size_t offset = le32(entry + 12), size = le32(entry + 4);
        if (found || offset > n - data || size > n - data - offset ||
            (size != 9 && size != 10) || memcmp(p + data + offset, title, size))
            return 0;
        found = 1;
    }
    return found;
}
