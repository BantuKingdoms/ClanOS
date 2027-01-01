/* C1 gui — the window "Którą sesję otworzyć?" (0.10.1 step 4, the owner's D4: sketch B). Opening the browser — from
 * the Start menu or its "Otwórz", the bar and the desktop (0.10.5 step 6, D12) — first asks which session: a tile
 * for every zone with the same image (C1_STREFY: a new session is a new row, nothing here changes), each with its
 * colour, its name and whether it remembers, or "otwarta" when its window is there (a click brings that window to the
 * front: nadzorca never starts a zone twice), or "zamyka się…" when it was closed and its machine still ends in the
 * background (0.10.2 step 1; a click is taken — nadzorca opens it again once the old machine ended, the owner's D2). It is drawn on the panel of the right-click menu (kontekst.c: K_WLASNE),
 * in the middle of the screen; a press outside it or "Anuluj" closes it. A session's name is the user's text: the log
 * says "sesja <zone>" (invariant 8). */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_log.h"

#define KAF_W 120
#define KAF_H 104
#define KAF_ODST 12
#define PAD 20
#define KAF_Y 58
#define DOL 44 /* the footer: a hairline and "Anuluj" */

/* the tiles in one row fit the panel of kontekst.c (more sessions of one image: a second row first) */
#define SESJE_MAKS ((KONT_SZER - 2 * PAD + KAF_ODST) / (KAF_W + KAF_ODST))
_Static_assert(SESJE_MAKS >= 3, "Ogólna, Bank, Prywatna w jednym rzędzie");
_Static_assert(KAF_Y + KAF_H + 16 + DOL <= KONT_WYS, "okienko sesji mieści się w panelu");

static int nr[C1_STREFY_MAKS], n, hover = -1;

/* The sessions of the zone of item `apl`: the zones with its image and a session's name. */
static int zbierz(int apl)
{
    const struct c1_strefa_opis *z = strefa_pozycji(apl) ? c1_strefa(strefa_pozycji(apl)) : NULL;
    n = 0;
    for (int s = 1; z != NULL && s <= C1_STREFY_MAKS && n < SESJE_MAKS; s++)
        if (nazwa_sesji(s)[0] && strcmp(c1_strefa(s)->obraz, z->obraz) == 0)
            nr[n++] = s;
    return n;
}

static int32_t sesje_szer(void)
{
    return 2 * PAD + n * KAF_W + (n - 1) * KAF_ODST;
}

static int32_t sesje_wys(void)
{
    return KAF_Y + KAF_H + 16 + DOL;
}

/* "Anuluj": its rectangle in the window */
static void anuluj(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *w = c1_tekst_szer(C1_CZ_TEKST, T("Anuluj")) + 24;
    *h = 32;
    *x = sesje_szer() - 8 - *w;
    *y = sesje_wys() - 38;
}

/* Under (x, y) in the window: a tile 0..n-1, SESJE_ANULUJ, or -1. */
#define SESJE_ANULUJ 100
static int pod(int32_t x, int32_t y)
{
    int32_t ax, ay, aw, ah;
    anuluj(&ax, &ay, &aw, &ah);
    if (x >= ax && x < ax + aw && y >= ay && y < ay + ah)
        return SESJE_ANULUJ;
    if (y < KAF_Y || y >= KAF_Y + KAF_H || x < PAD)
        return -1;
    int i = (x - PAD) / (KAF_W + KAF_ODST);
    return i < n && (x - PAD) % (KAF_W + KAF_ODST) < KAF_W ? i : -1;
}

static void kafelek(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int i)
{
    const struct c1_strefa_opis *z = c1_strefa(nr[i]);
    const char *stan = okno_aplikacji(POZYCJA_STREFY(nr[i])) != NULL ? T("otwarta")
                       : sesja_zamyka_sie(nr[i])                      ? T("zamyka się…")
                       : sesja_pamieta(nr[i])                         ? T("pamięta")
                                                                      : T("zapomina");
    const char *nazwa = nazwa_sesji(nr[i]);
    int32_t nw = c1_tekst_szer(C1_CZ_TEKST_MOCNA, nazwa);
    c1_zaokraglony(o, (float)x, (float)y, KAF_W, KAF_H, 10, c1_kolor(i == hover ? m->najechanie : m->pole, 255));
    c1_obrys(o, (float)x, (float)y, KAF_W, KAF_H, 10, i == hover ? 1.5f : 1.0f,
             i == hover ? c1_kolor(z->kolor, 255) : c1_kolor(m->tekst, 22));
    c1_kolo(o, (float)x + KAF_W / 2.0f, (float)y + 28, 11, c1_kolor(z->kolor, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + (nw < KAF_W - 12 ? (KAF_W - nw) / 2 : 6), y + 66, nazwa, c1_kolor(m->tekst, 255),
             KAF_W - 12);
    c1_tekst(o, C1_CZ_MALA, x + (KAF_W - c1_tekst_szer(C1_CZ_MALA, stan)) / 2, y + 88, stan, c1_kolor(m->tekst2, 255), 0);
}

static void sesje_rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y)
{
    int32_t w = sesje_szer(), h = sesje_wys(), ax, ay, aw, ah;
    c1_cien(o, (float)x, (float)y, (float)w, (float)h, 16, 4, 16, 60);
    c1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, 16, c1_kolor(m->tlo, m->panel_alfa));
    c1_obrys(o, (float)x, (float)y, (float)w, (float)h, 16, 1.0f, c1_kolor(m->tekst, 22));
    c1_ikona(o, C1_IK_PRZEGLADARKA, (float)x + PAD, (float)y + 20, 20, c1_kolor(m->tekst2, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + PAD + 30, y + 36, T("Którą sesję otworzyć?"), c1_kolor(m->tekst, 255), w - PAD * 2 - 30);
    for (int i = 0; i < n; i++) {
        char nazwa[16]; /* "sesja 2": the user's name of a session never goes to the screen's description */
        kafelek(o, m, x + PAD + i * (KAF_W + KAF_ODST), y + KAF_Y, i);
        /* c1: opis ekranu */
        snprintf(nazwa, sizeof nazwa, "sesja %d", nr[i]);
        c1_el(C1_EL_KAFELEK, nazwa, x + PAD + i * (KAF_W + KAF_ODST), y + KAF_Y, KAF_W, KAF_H, 0);
    }
    c1_prostokat(o, x + 16, y + h - DOL, w - 32, 1, c1_kolor(m->tekst, 22));
    anuluj(&ax, &ay, &aw, &ah);
    if (hover == SESJE_ANULUJ)
        c1_zaokraglony(o, (float)(x + ax), (float)(y + ay), (float)aw, (float)ah, 8, c1_kolor(m->najechanie, 255));
    c1_tekst(o, C1_CZ_TEKST, x + ax + 12, y + ay + 22, T("Anuluj"), c1_kolor(m->tekst2, 255), 0);
    c1_el(C1_EL_PRZYCISK, "Anuluj", x + ax, y + ay, aw, ah, 0);
}

/* The tests click by this line: the centre of every tile and of "Anuluj" on the screen. */
static void sesje_loguj(int32_t x, int32_t y)
{
    char buf[200];
    size_t d = 0;
    int32_t ax, ay, aw, ah;
    /* c1: napis do logu */
    for (int i = 0; i < n && d < sizeof buf - 40; i++)
        d += (size_t)snprintf(buf + d, sizeof buf - d, "sesja %d %d,%d; ", nr[i],
                              x + PAD + i * (KAF_W + KAF_ODST) + KAF_W / 2, y + KAF_Y + KAF_H / 2);
    anuluj(&ax, &ay, &aw, &ah);
    c1_log(TAG, "okienko (sesje): %sAnuluj %d,%d", buf, x + ax + aw / 2, y + ay + ah / 2);
}

/* The pointer over the window (x, y in it). */
static void sesje_wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    int w = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(x, y);
    int poza = x < 0 || y < 0 || x >= sesje_szer() || y >= sesje_wys();
    if (w != hover) {
        hover = w;
        kontekst.brudna = 1;
    }
    if (rodzaj == C1_WSK_WCISNIECIE && poza) {
        kontekst_zamknij();
        return;
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk != C1_PRZYCISK_LEWY || w < 0)
        return;
    kontekst_zamknij();
    if (w == SESJE_ANULUJ) {
        c1_log(TAG, "okienko (sesje): Anuluj");
    } else {
        c1_log(TAG, "okienko (sesje): sesja %d", nr[w]);
        otworz_aplikacje(POZYCJA_STREFY(nr[w]));
    }
}

static const struct okienko_wlasne okienko = { sesje_rysuj, sesje_loguj, sesje_wskaznik, NULL, 0 };

void sesje_wybierz(int apl)
{
    pokaz_menu(0);
    if (zbierz(apl) < 2) { /* one session (or none known yet): no question — that session, or the line's own zone */
        otworz_aplikacje(POZYCJA_STREFY(n == 1 ? nr[0] : strefa_pozycji(apl)));
        return;
    }
    hover = -1;
    kontekst_wlasne(&okienko, (uint32_t)apl, (k.szer_ekranu - sesje_szer()) / 2, k.wys_ekranu / 3);
}
