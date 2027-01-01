/* C1 — the colour of a zone window's title bar (src/wspolne/c1_ramka.c, 0.20.0, ADR 0086): the colour most samples show
 * (a logo or a button at the edge does not colour the bar), when a new colour moves the bar, the transition, light or
 * dark text. */
#include "c1_ramka.h"
#include "c1_test_host.h"

static void t_kolor(void)
{
    uint32_t px[C1_RAMKA_PROBKI];
    for (unsigned i = 0; i < C1_RAMKA_PROBKI; i++)
        px[i] = 0xff5865f2u; /* a blue bar */
    EXPECT(c1_ramka_kolor(px, C1_RAMKA_PROBKI) == 0x5865f2u); /* the top byte ignored */
    for (unsigned i = 0; i < 20; i++)
        px[i] = 0xffffffffu; /* a white logo over a third of it */
    EXPECT(c1_ramka_kolor(px, C1_RAMKA_PROBKI) == 0x5865f2u);
    for (unsigned i = 20; i < 30; i++)
        px[i] = 0x005866f3u; /* noise in the same bucket: averaged in */
    EXPECT(!c1_ramka_rozne(c1_ramka_kolor(px, C1_RAMKA_PROBKI), 0x5865f2u));
    EXPECT(c1_ramka_kolor(px, 0) == 0);
    EXPECT(c1_ramka_kolor(px, 1) == 0xffffffu);
    px[0] = 0x101010u, px[1] = 0xf0f0f0u; /* equal buckets: the first one */
    EXPECT(c1_ramka_kolor(px, 2) == 0x101010u);
    for (unsigned i = 0; i < C1_RAMKA_PROBKI; i++)
        px[i] = i % 2 ? 0x000000u : 0xfffffeu; /* half and half: the first again, its own average */
    EXPECT(c1_ramka_kolor(px, C1_RAMKA_PROBKI) == 0xfffffeu);
    EXPECT(c1_ramka_kolor(px, 1000) == 0xfffffeu); /* more than 64: only the first 64 */
}

static void t_rozne(void)
{
    EXPECT(!c1_ramka_rozne(0x808080u, 0x808080u));
    EXPECT(!c1_ramka_rozne(0x808080u, 0x868080u)); /* 6: not yet */
    EXPECT(c1_ramka_rozne(0x808080u, 0x878080u));
    EXPECT(c1_ramka_rozne(0x808080u, 0x808079u));
    EXPECT(!c1_ramka_rozne(0xff808080u, 0x00808080u)); /* the top byte: not a colour */
}

static void t_przejscie(void)
{
    EXPECT(c1_ramka_przejscie(0x000000u, 0xffffffu, 0) == 0x000000u);
    EXPECT(c1_ramka_przejscie(0x000000u, 0xffffffu, 1000) == 0xffffffu);
    EXPECT(c1_ramka_przejscie(0x000000u, 0xffffffu, 5000) == 0xffffffu);
    EXPECT(c1_ramka_przejscie(0x000000u, 0xfe00feu, 500) == 0x7f007fu); /* half way at half time */
    EXPECT((c1_ramka_przejscie(0x000000u, 0x0000ffu, 100) & 255u) < 26u); /* slow at the start (eased) */
    EXPECT((c1_ramka_przejscie(0x000000u, 0x0000ffu, 900) & 255u) > 229u); /* and at the end */
    for (unsigned t = 0, stare = 0; t <= 1000; t += 50) { /* never backwards */
        unsigned c = c1_ramka_przejscie(0x000000u, 0x0000ffu, t) & 255u;
        EXPECT(c >= stare);
        stare = c;
    }
}

static void t_jasna(void)
{
    EXPECT(c1_ramka_jasna(0xffffffu) && c1_ramka_jasna(0xfaf9f5u) && c1_ramka_jasna(0xf0f0f0u));
    EXPECT(!c1_ramka_jasna(0x000000u) && !c1_ramka_jasna(0x1e1f22u) && !c1_ramka_jasna(0x2b2a27u));
    EXPECT(!c1_ramka_jasna(0x5865f2u)); /* the blue of Discord's bar: white text */
    EXPECT(c1_ramka_jasna(0xa0a0a0u));  /* a mid grey: black text has more contrast */
    EXPECT(c1_ramka_jasna(0xffd700u));  /* yellow */
    EXPECT(!c1_ramka_jasna(0x0000ffu)); /* pure blue */
}

int main(void)
{
    t_kolor();
    t_rozne();
    t_przejscie();
    t_jasna();
    return C1_TEST_KONIEC("test_ramka");
}
