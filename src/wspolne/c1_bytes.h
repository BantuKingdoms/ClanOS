/* C1 — little-endian integers in on-disk formats (manifest, layout block, battery history, skarbiec). */
#ifndef C1_BYTES_H
#define C1_BYTES_H

#include <stddef.h>
#include <stdint.h>

static inline uint64_t c1_read_le(const uint8_t *p, int n)
{
    uint64_t v = 0;
    while (n-- > 0)
        v = v << 8 | p[n];
    return v;
}

static inline void c1_write_le(uint8_t *p, uint64_t v, int n)
{
    int i;
    for (i = 0; i < n; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static inline uint16_t c1_read16(const uint8_t *p) { return (uint16_t)c1_read_le(p, 2); }
static inline uint32_t c1_read32(const uint8_t *p) { return (uint32_t)c1_read_le(p, 4); }
static inline uint64_t c1_read64(const uint8_t *p) { return c1_read_le(p, 8); }
/* big-endian (0.17.5: the headers of MP3, FLAC, ID3v2) */
static inline uint32_t c1_read32be(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}
static inline void c1_write16(uint8_t *p, uint16_t v) { c1_write_le(p, v, 2); }
static inline void c1_write32(uint8_t *p, uint32_t v) { c1_write_le(p, v, 4); }
static inline void c1_write64(uint8_t *p, uint64_t v) { c1_write_le(p, v, 8); }

static inline int c1_all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (p[i] != 0)
            return 0;
    return 1;
}

#endif
