/* C1 — the spare characters (0.31.0, ADR 0123): pictures of the characters the fonts compiled into the programs do not have —
 * other alphabets, Chinese, Japanese and Korean, emoji. One file of the core, /rdzen/czcionki/znaki, made at build time by
 * narzedzia/znaki.c from IBM Plex, Noto Sans CJK and Noto Color Emoji. Nadzorca opens it, ekran hands it to every program with
 * a window of C1 (ZNAKI), and the program maps it read only: one copy for all, and only the pages it needs are read.
 *
 * Nothing in it is parsed as a font. The layout: the header; the tables of struct c1_znak, each sorted by `kod`; the pictures.
 * The file is under dm-verity, yet every offset is checked (c1_znaki_sprawdz and each look-up). */
#ifndef C1_ZNAKI_H
#define C1_ZNAKI_H

#include <stdint.h>

#include "c1_czcionka.h"
#include "c1_skala_auto.h"

#define C1_ZNAKI_ZNAK 0x315a4e4bu /* "KNZ1" */
#define C1_ZNAKI_EM 30            /* the size of the patterns, px */
#define C1_ZNAKI_STYLE C1_CZ_ZEGAR /* the styles with letters: all before the big digits */
#define C1_ZNAKI_MAKS (64u << 20) /* a file larger than this is not ours */

enum c1_znak_rodzaj {
    C1_ZN_DOKLADNY = 0, /* 8-bit coverage, made for one style at one scale (other alphabets of IBM Plex) */
    C1_ZN_WZOR = 1,     /* a pattern: 4-bit coverage at C1_ZNAKI_EM, the left pixel in the high half; drawn in any size */
    C1_ZN_KOLOR = 2,    /* a pattern in colour: premultiplied ARGB at C1_ZNAKI_EM (emoji) */
};

struct c1_znak {
    uint32_t kod;
    int8_t lewo, gora;  /* as in struct c1_glif */
    uint8_t szer, wys;
    uint16_t krok;      /* 1/64 px; of a pattern — at C1_ZNAKI_EM; 0: drawn over the character before it, or not at all */
    uint8_t rodzaj, zero;
    uint32_t dane;      /* bytes from the start of the file */
};
_Static_assert(sizeof(struct c1_znak) == 16, "struct c1_znak");

struct c1_znaki_tablica {
    uint32_t od, n; /* bytes from the start of the file (a multiple of 4), entries */
};
struct c1_znaki_nagl {
    uint32_t znak, rozmiar;
    struct c1_znaki_tablica dokladne[C1_SKALE_LICZBA][C1_ZNAKI_STYLE], wspolne;
};
_Static_assert(sizeof(struct c1_znaki_nagl) == 16 + 8 * C1_SKALE_LICZBA * C1_ZNAKI_STYLE, "struct c1_znaki_nagl");

#endif
