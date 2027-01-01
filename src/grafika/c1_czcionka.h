/* C1 — bitmap fonts for the native GUI (ADR 0009).
 *
 * Glyphs are rasterised at BUILD time on the host (narzedzia/czcionki.c, FreeType, IBM Plex Sans
 * and Serif from Ubuntu's fonts-ibm-plex, OFL-1.1) into 8-bit coverage bitmaps compiled into the
 * programs. Nothing parses font files at run time: the GUI processes only index fixed tables. */
#ifndef C1_CZCIONKA_H
#define C1_CZCIONKA_H

#include <stdint.h>

#include "c1_skala.h"

struct c1_glif {
    uint32_t kod;         /* Unicode code point */
    int16_t lewo, gora;   /* bitmap offset from the pen position: x, and y above the baseline */
    uint16_t szer, wys;   /* bitmap size */
    uint16_t krok;        /* advance in 1/64 px */
    uint32_t dane;        /* offset into c1_czcionka.piksele */
};

struct c1_czcionka {
    const struct c1_glif *glify; /* sorted by kod */
    uint16_t n;
    int16_t wznos, opad, linia;  /* ascender (px, > 0), descender (px, < 0), line height (px) */
    const uint8_t *piksele;
};

/* The styles, one row each: name, font file, size at 100 % (px), digits only (0/1). narzedzia/czcionki.c bakes every
 * row at every scale of C1_SKALE: glyphs at the exact scaled size (13 px is 9.75, 13, 16.25 and 19.5 px), advances
 * scaled from 100 % — a text is as wide in interface px at every scale as at 100 %. */
#define C1_STYLE(X)                                                                                                     \
    X(C1_CZ_MALA, "IBMPlexSans-Regular.ttf", 13, 0)       /* the small text */                                     \
    X(C1_CZ_MALA_MOCNA, "IBMPlexSans-Medium.ttf", 13, 0)  /* the small text, medium */                             \
    X(C1_CZ_TEKST, "IBMPlexSans-Regular.ttf", 15, 0)      /* the text */                                           \
    X(C1_CZ_TEKST_MOCNA, "IBMPlexSans-Medium.ttf", 15, 0) /* the text, medium */                                   \
    X(C1_CZ_TYTUL, "IBMPlexSerif-Regular.ttf", 24, 0)     /* titles */                                             \
    X(C1_CZ_ZEGAR, "IBMPlexSerif-Light.ttf", 64, 1)       /* the big clock and the Kalkulator: digits, ':' ' ' ',' '-' 'e' */

#define C1_CZ_NR(nazwa, plik, px, cyfry) nazwa,
enum c1_cz { C1_STYLE(C1_CZ_NR) C1_CZ_LICZBA };
#undef C1_CZ_NR

/* Every style at every scale: c1_czcionki[c1_skala_nr()][styl]. Programs draw text with c1_tekst (c1_rysuj.h), which
 * picks the set of the process's scale. */
extern const struct c1_czcionka c1_czcionki[C1_SKALE_LICZBA][C1_CZ_LICZBA];

/* The glyph for `kod`, or NULL. Binary search, no allocation. */
const struct c1_glif *c1_glif(const struct c1_czcionka *c, uint32_t kod);

#endif
