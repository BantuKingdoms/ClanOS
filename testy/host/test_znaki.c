/* Host unit tests for the spare characters (0.31.0, ADR 0123): the file's checks (src/przybornik/c1_znaki.c), drawing a pattern
 * at another size, text that mixes them with the fonts, whole signs for a cursor and lines without spaces (c1_tekst.c).
 * The file here is a small made-up one; the real one is checked by narzedzia/znaki.c when it is made. ASan/UBSan build. */
#include <stdio.h>
#include <string.h>

#include "c1_rysuj.h"
#include "c1_test_host.h"
#include "c1_znaki_rys.h"

#define PLIK 16384
#define BIALY 0xffffffffu

/* Four spare characters: 日 (a full 4-bit block 30 × 30), 半 (its left half only), an emoji (a red square) and VS16. */
static _Alignas(8) uint8_t plik[PLIK];
static struct c1_znaki_nagl *const g = (void *)plik;

static void zloz(void)
{
    struct c1_znak *z = (void *)(plik + sizeof *g);
    uint32_t od = (uint32_t)(sizeof *g + 6 * sizeof *z);
    memset(plik, 0, sizeof plik);
    g->znak = C1_ZNAKI_ZNAK;
    g->rozmiar = PLIK;
    for (int s = 0; s < C1_SKALE_LICZBA; s++)
        for (int c = 0; c < C1_ZNAKI_STYLE; c++)
            g->dokladne[s][c].od = sizeof *g;
    g->dokladne[C1_SKALA_100][C1_CZ_TEKST].n = 1;
    z[0] = (struct c1_znak){ 0xe4 /* ä */, 0, 10, 8, 10, 8 * 64, C1_ZN_DOKLADNY, 0, od };
    memset(plik + od, 255, 80);
    od += 80;
    g->wspolne = (struct c1_znaki_tablica){ (uint32_t)(sizeof *g + sizeof *z), 5 };
    z[1] = (struct c1_znak){ 0x534a, 0, 26, 30, 30, 30 * 64, C1_ZN_WZOR, 0, od + 450 };
    z[2] = (struct c1_znak){ 0x65e5, 0, 26, 30, 30, 30 * 64, C1_ZN_WZOR, 0, od };
    z[3] = (struct c1_znak){ 0xfe0f, 0, 0, 0, 0, 0, C1_ZN_WZOR, 0, od };
    z[4] = (struct c1_znak){ 0x1f534, 0, 26, 32, 32, 34 * 64, C1_ZN_KOLOR, 0, od + 900 };
    z[5] = (struct c1_znak){ 0x1f535, 0, 26, 255, 255, 34 * 64, C1_ZN_KOLOR, 0, PLIK - 100 }; /* its picture ends past the file */
    memset(plik + od, 255, 450);
    for (uint32_t y = 0; y < 30; y++)
        memset(plik + od + 450 + y * 15u, 255, 7), plik[od + 450 + y * 15u + 7] = 0xf0;
    for (int i = 0; i < 32 * 32; i++)
        memcpy(plik + od + 900 + i * 4, (uint8_t[]){ 0, 0, 255, 255 }, 4);
}

static void t_plik(void)
{
    struct c1_znaki_tablica dobra;
    zloz();
    EXPECT(c1_znaki_sprawdz(plik, PLIK));
    EXPECT(!c1_znaki_sprawdz(plik, PLIK - 4) && !c1_znaki_sprawdz(plik, sizeof *g - 1) && !c1_znaki_sprawdz(plik, 0));
    g->znak ^= 1;
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    g->znak ^= 1;
    dobra = g->wspolne;
    g->wspolne.n = (PLIK - dobra.od) / 16 + 1;
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    g->wspolne = (struct c1_znaki_tablica){ PLIK + 4, 0 };
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    g->wspolne = (struct c1_znaki_tablica){ dobra.od + 1, 1 };
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    g->wspolne = (struct c1_znaki_tablica){ dobra.od, UINT32_MAX };
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    g->wspolne = dobra;
    g->dokladne[3][4].n = PLIK;
    EXPECT(!c1_znaki_sprawdz(plik, PLIK));
    zloz();
}

static void t_szukanie(void)
{
    c1_znaki_ustaw(NULL, 0);
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0x65e5) == NULL);
    c1_znaki_ustaw(plik, PLIK);
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0x65e5) != NULL && c1_znaki_szukaj(C1_SKALA_75, C1_CZ_TYTUL, 0x65e5) != NULL);
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0xe4) != NULL && c1_znaki_szukaj(C1_SKALA_150, C1_CZ_TEKST, 0xe4) == NULL);
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_ZEGAR, 0x65e5) == NULL && c1_znaki_szukaj(9, C1_CZ_TEKST, 0x65e5) == NULL);
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0x1f535) == NULL); /* its picture ends past the file */
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0x65e6) == NULL && c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0) == NULL);
    ((struct c1_znak *)(void *)(plik + g->wspolne.od))[1].rodzaj = 7;
    EXPECT(c1_znaki_szukaj(C1_SKALA_100, C1_CZ_TEKST, 0x65e5) == NULL);
    zloz();
}

static uint32_t px[64 * 64];
static struct c1_obraz o = { .szer = 64, .wys = 64, .krok = 64, .px = px };

static uint32_t punkt(int x, int y)
{
    return px[y * 64 + x];
}

static void t_rysowanie(void)
{
    memset(px, 0, sizeof px);
    /* 15 px: half of the pattern — 15 × 15, the top 13 above the baseline, whole edges */
    EXPECT(c1_tekst(&o, C1_CZ_TEKST, 10, 30, "\xe6\x97\xa5", BIALY, 0) == 15);
    EXPECT(punkt(10, 17) == BIALY && punkt(24, 31) == BIALY && punkt(9, 20) == 0 && punkt(25, 20) == 0 && punkt(12, 16) == 0 &&
           punkt(12, 32) == 0);
    memset(px, 0, sizeof px);
    EXPECT(c1_tekst(&o, C1_CZ_TEKST, 10, 30, "\xe5\x8d\x8a", BIALY, 0) == 15); /* the left half: its middle column half covered */
    EXPECT(punkt(16, 20) == BIALY && (punkt(17, 20) >> 24) > 100 && (punkt(17, 20) >> 24) < 156 && punkt(18, 20) == 0);
    memset(px, 0, sizeof px);
    EXPECT(c1_tekst(&o, C1_CZ_TEKST, 10, 30, "\xf0\x9f\x94\xb4\xef\xb8\x8f", 0xff112233u, 0) == 17); /* its own colour; VS16: nothing */
    EXPECT(punkt(12, 20) == 0xffff0000u);
    c1_tekst(&o, C1_CZ_TEKST, 10, 30, "\xc3\xa4", BIALY, 0);
    EXPECT(punkt(10, 20) == BIALY && punkt(17, 29) == BIALY);
    EXPECT(c1_tekst_szer(C1_CZ_TEKST, "\xe6\x97\xa5" "a") == c1_tekst_szer(C1_CZ_TEKST, "a") + 15);
    EXPECT(c1_tekst_szer(C1_CZ_TEKST, "\xe6\x97\xa6") == c1_tekst_szer(C1_CZ_TEKST, "?")); /* no font has it */
    /* past every edge, cut to a width, at every scale */
    for (int s = 0; s < 4; s++) {
        c1_skala_ustaw((int[]){ 75, 100, 125, 150 }[s]);
        for (int cz = 0; cz < C1_CZ_LICZBA; cz++)
            for (int x = -40; x < 90; x += 13)
                c1_tekst(&o, (enum c1_cz)cz, x, x + 11, "\xe6\x97\xa5\xf0\x9f\x94\xb4\xc3\xa4\xe5\x8d\x8a", BIALY, x > 40 ? 20 : 0);
        EXPECT(c1_znak_krok(C1_CZ_TEKST, 0x65e5) == 15 * 64);
    }
    c1_skala_ustaw(100);
}

/* The bytes of the signs of `s`, forwards, and the same back. */
static int znaki_co(const char *s, const size_t *dl)
{
    size_t n = strlen(s), p = 0, i;
    for (i = 0; dl[i] != 0; i++) {
        size_t k = c1_znak_koniec(s, n, p);
        if (k != p + dl[i] || c1_znak_poczatek(s, k) != p)
            return 0;
        p = k;
    }
    return p == n && c1_znak_koniec(s, n, n) == n && c1_znak_poczatek(s, 0) == 0;
}

static void t_cale_znaki(void)
{
    EXPECT(znaki_co("a\xc5\xbc" "b", (size_t[]){ 1, 2, 1, 0 }));
    EXPECT(znaki_co("o\xcc\x81x", (size_t[]){ 3, 1, 0 }));                                    /* o + ´ */
    EXPECT(znaki_co("\xe2\x9d\xa4\xef\xb8\x8f!", (size_t[]){ 6, 1, 0 }));                     /* a heart and its look */
    EXPECT(znaki_co("\xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd\xe6\x97\xa5", (size_t[]){ 8, 3, 0 }));  /* a thumb and its skin */
    EXPECT(znaki_co("\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb.", (size_t[]){ 11, 1, 0 })); /* a woman and a laptop */
    EXPECT(znaki_co("\n\xcc\x81" "a", (size_t[]){ 3, 1, 0 }) || c1_znak_poczatek("\n\xcc\x81" "a", 3) == 1); /* a mark alone in a line */
    EXPECT(znaki_co("\xff\xfe" "a", (size_t[]){ 1, 1, 1, 0 }));                               /* broken bytes: one by one */
    EXPECT(c1_znak_koniec("\xe6\x97", 2, 0) >= 1);                                            /* cut in the middle: never past the end */
}

static void t_lamanie(void)
{
    EXPECT(c1_mozna_lamac(0x65e5, 0x672c) && c1_mozna_lamac('a', 0x65e5) && c1_mozna_lamac(0x65e5, 'a'));
    EXPECT(!c1_mozna_lamac('a', 'b') && !c1_mozna_lamac('a', 0x105));
    EXPECT(!c1_mozna_lamac(0x65e5, 0x3002) && !c1_mozna_lamac(0x65e5, 0xff09) && !c1_mozna_lamac(0x300c, 0x65e5));
    EXPECT(c1_mozna_lamac(0x3002, 0x65e5) && !c1_mozna_lamac(0x30c7, 0x30fc)); /* after a full stop; never before a long mark */
    EXPECT(!c1_mozna_lamac(0x1f469, 0x200d) && !c1_mozna_lamac(0x200d, 0x1f4bb) && !c1_mozna_lamac(0x1f44d, 0x1f3fd));
}

int main(void)
{
    t_plik();
    t_szukanie();
    t_rysowanie();
    t_cale_znaki();
    t_lamanie();
    return C1_TEST_KONIEC("test_znaki");
}
