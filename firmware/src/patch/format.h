/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { NBANKS = 4, PATCH_SLOTS = 128, PATCH_HEADER = 28, PATCH_MAX = 2304,
       BANK_HEADER = 8 + 2 * PATCH_SLOTS, BANK_COPY = 32768, BANK_ROOM = BANK_COPY - 32 };

static inline unsigned patch_u16(const uint8_t *p)
{
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static inline uint32_t patch_u32(const uint8_t *p)
{
    return patch_u16(p) | (uint32_t)patch_u16(p + 2) << 16;
}

static inline void patch_put16(uint8_t *p, unsigned x)
{
    p[0] = (uint8_t)x;
    p[1] = (uint8_t)(x >> 8);
}

static inline void patch_put32(uint8_t *p, uint32_t x)
{
    patch_put16(p, x);
    patch_put16(p + 2, x >> 16);
}

static uint32_t patch_crc(uint32_t crc, const uint8_t *p, unsigned n)
{
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (unsigned i = 0; i < 8; i++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* PRP1 + version, flags, name, count, reserved, sorted entries and trailing CRC. */
static int patch_valid(const uint8_t *p, unsigned len)
{
    if (len < PATCH_HEADER + 4u || len > PATCH_MAX || memcmp(p, "PRP1", 4) ||
        patch_u16(p + 4) != 1 || patch_u16(p + 26) != 0 ||
        len != PATCH_HEADER + 4u + 4u * patch_u16(p + 24))
        return 0;
    for (unsigned i = 8; i < 24; i++)
        if (p[i] && (p[i] < 32 || p[i] > 126))
            return 0;
    unsigned prior = 0;
    for (unsigned off = PATCH_HEADER; off < len - 4u; off += 4) {
        unsigned id = patch_u16(p + off);
        if (id <= prior || id >= 0x8000u)
            return 0;
        prior = id;
    }
    return patch_crc(0, p, len - 4u) == patch_u32(p + len - 4u);
}

static unsigned bank_size(const uint8_t *header)
{
    if (memcmp(header, "PRB1", 4) || patch_u16(header + 4) != 1 || patch_u16(header + 6) != PATCH_SLOTS)
        return 0;
    unsigned bytes = BANK_HEADER;
    for (unsigned i = 0; i < PATCH_SLOTS; i++) {
        unsigned n = patch_u16(header + 8u + 2u * i);
        if (n && (n < PATCH_HEADER + 4u || n > PATCH_MAX || n % 4u))
            return 0;
        bytes += n;
    }
    return bytes <= BANK_ROOM ? bytes : 0u;
}
