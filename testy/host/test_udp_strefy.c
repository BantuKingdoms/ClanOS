/* C1 — host test of the frames of a zone's UDP port (src/wspolne/c1_udp_strefy.c; 0.14.0 step 4, ADR 0071): a datagram
 * there and back byte by byte, the smallest and the largest, ODMOWA, frames given in parts (wait), two in one buffer;
 * NEGATIVE: ODMOWA from the zone, unknown types, length 0 and over C1_UDP_DANE_MAKS, ODMOWA with a datagram, port 0 (far
 * and the zone's), far addresses that are no host (0.x, 127.x, multicast, broadcast), a frame that does not fit. */
#include <string.h>

#include "c1_test_host.h"
#include "c1_udp_strefy.h"

static uint8_t b[2 * C1_UDP_RAMKA_MAKS];

/* The 12-byte header as the zone would write it. */
static void naglowek(uint16_t typ, uint16_t dl, uint32_t adres, uint16_t port, uint16_t nasz)
{
    uint8_t h[C1_UDP_NAGLOWEK] = { (uint8_t)typ, (uint8_t)(typ >> 8), (uint8_t)dl, (uint8_t)(dl >> 8), (uint8_t)adres,
                                   (uint8_t)(adres >> 8), (uint8_t)(adres >> 16), (uint8_t)(adres >> 24),
                                   (uint8_t)port, (uint8_t)(port >> 8), (uint8_t)nasz, (uint8_t)(nasz >> 8) };
    memcpy(b, h, sizeof h);
}

static int zla(int od_strefy)
{
    struct c1_udp_ramka r;
    return c1_udp_czytaj(b, sizeof b, od_strefy, &r) == -1;
}

int main(void)
{
    static uint8_t dane[C1_UDP_DANE_MAKS + 1];
    struct c1_udp_ramka r = { C1_UDP_DANE, 0x0A000202u, 8791, 40000, dane, 100 }, o;
    size_t n, i;
    for (i = 0; i < sizeof dane; i++)
        dane[i] = (uint8_t)(i * 7 + 3);
    n = c1_udp_zapisz(&r, b, sizeof b);
    EXPECT(n == C1_UDP_NAGLOWEK + 100);
    EXPECT(b[0] == 1 && b[1] == 0 && b[2] == 100 && b[4] == 2 && b[5] == 2 && b[6] == 0 && b[7] == 10 && b[8] == 0x57 &&
           b[9] == 0x22); /* little-endian, the address as a number */
    EXPECT(c1_udp_czytaj(b, n, 1, &o) == (int)n && o.typ == C1_UDP_DANE && o.adres == r.adres && o.port == 8791 &&
           o.nasz == 40000 && o.dl == 100 && o.dane == b + C1_UDP_NAGLOWEK && memcmp(o.dane, dane, 100) == 0);
    for (i = 0; i < n; i++) /* given in parts: wait, never a wrong frame */
        EXPECT(c1_udp_czytaj(b, i, 1, &o) == 0);
    r.dl = 1;
    EXPECT(c1_udp_zapisz(&r, b, sizeof b) == C1_UDP_NAGLOWEK + 1 && c1_udp_czytaj(b, sizeof b, 0, &o) == 13 && o.dl == 1);
    r.dl = C1_UDP_DANE_MAKS;
    n = c1_udp_zapisz(&r, b, sizeof b);
    EXPECT(n == C1_UDP_RAMKA_MAKS && c1_udp_czytaj(b, n, 1, &o) == (int)n && memcmp(o.dane, dane, C1_UDP_DANE_MAKS) == 0);
    EXPECT(c1_udp_zapisz(&r, b, n - 1) == 0); /* does not fit */
    /* two frames in one buffer: the first, then the second after it */
    r.dl = 5;
    n = c1_udp_zapisz(&r, b, sizeof b);
    r = (struct c1_udp_ramka){ C1_UDP_ODMOWA, 0x5DB8D822u, 443, 1, NULL, 0 };
    EXPECT(c1_udp_zapisz(&r, b + n, sizeof b - n) == C1_UDP_NAGLOWEK);
    EXPECT(c1_udp_czytaj(b, sizeof b, 0, &o) == (int)n && c1_udp_czytaj(b + n, sizeof b - n, 0, &o) == C1_UDP_NAGLOWEK &&
           o.typ == C1_UDP_ODMOWA && o.adres == 0x5DB8D822u && o.dl == 0 && o.dane == NULL);
    EXPECT(c1_udp_czytaj(b + n, sizeof b - n, 1, &o) == -1); /* NEGATIVE: ODMOWA from the zone */
    /* NEGATIVE: writing what breaks the rules */
    r = (struct c1_udp_ramka){ C1_UDP_DANE, 0x0A000202u, 1, 1, dane, 0 };
    EXPECT(c1_udp_zapisz(&r, b, sizeof b) == 0);
    r.dl = C1_UDP_DANE_MAKS + 1;
    EXPECT(c1_udp_zapisz(&r, b, sizeof b) == 0);
    r = (struct c1_udp_ramka){ C1_UDP_ODMOWA, 0x0A000202u, 1, 1, dane, 3 };
    EXPECT(c1_udp_zapisz(&r, b, sizeof b) == 0);
    r = (struct c1_udp_ramka){ C1_UDP_DANE, 0x7F000001u, 1, 1, dane, 3 };
    EXPECT(c1_udp_zapisz(&r, b, sizeof b) == 0);
    /* NEGATIVE: reading what breaks the rules — every field */
    memset(b, 0, sizeof b);
    naglowek(0, 1, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(3, 1, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(0x101, 1, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_DANE, 0, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_DANE, C1_UDP_DANE_MAKS + 1, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_DANE, 0xFFFF, 0x0A000202u, 1, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_ODMOWA, 1, 0x0A000202u, 1, 1);
    EXPECT(zla(0));
    naglowek(C1_UDP_DANE, 1, 0x0A000202u, 0, 1);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_DANE, 1, 0x0A000202u, 1, 0);
    EXPECT(zla(1) && zla(0));
    naglowek(C1_UDP_DANE, 1, 0x00000001u, 1, 1);
    EXPECT(zla(1));
    naglowek(C1_UDP_DANE, 1, 0x7F000001u, 1, 1);
    EXPECT(zla(1));
    naglowek(C1_UDP_DANE, 1, 0xE00000FBu, 1, 1); /* multicast (mDNS) */
    EXPECT(zla(1));
    naglowek(C1_UDP_DANE, 1, 0xFFFFFFFFu, 1, 1);
    EXPECT(zla(1));
    naglowek(C1_UDP_DANE, 1, 0x0A000202u, 1, 1); /* and the same frame right: taken */
    EXPECT(c1_udp_czytaj(b, sizeof b, 1, &o) == 13);
    EXPECT(c1_udp_czytaj(b, 11, 1, &o) == 0); /* the header not whole yet: wait */
    return C1_TEST_KONIEC("udp_strefy");
}
