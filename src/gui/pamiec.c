/* C1 gui — the computer's memory for C1 and the sessions (0.10.1 step 3, T6; the owner's D3: window A).
 *   - which zone's window has the focus goes to nadzorca (STREFA_FOKUS): its rozdzielacz takes unused memory from the
 *     sessions in the background first;
 *   - when no balloon can take more, nadzorca sends every session's share (STREFA_PRZYDZIAL) and MALO_PAMIECI: the
 *     window "Mało pamięci" in the middle of the screen — the sessions with their memory, "w oknie" at the focused one,
 *     "Zamknij" at each (it closes that session's window: the browser saves and ends) and "Później".
 * Drawn on the panel of the right-click menu (kontekst.c: K_WLASNE). The log says "sesja <zone>", never a name. */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_liczba.h"
#include "c1_log.h"

#define SZER 380
#define PAD 20
#define LISTA_Y 104
#define WIERSZ 44
#define DOL 52 /* the footer: a hairline and "Później" */
#define PRZ_W 92
#define PRZ_H 28
/* the rows that fit in the panel (0.14.0 step 1b: more zones with a window than rows — the test image has 5; a user's
 * C1 the 3 sessions and its applications from the Sklep: the first ones in their order) */
#define WIERSZE ((KONT_WYS - LISTA_Y - 8 - DOL) / WIERSZ)
_Static_assert(SZER <= KONT_SZER && WIERSZE >= 4, "okienko w panelu");

static struct {
    int32_t uzywa, moze, fokus;
} przydzial[C1_STREFY_MAKS + 1];
static int nr[C1_STREFY_MAKS], n, hover = -1;
#define POZNIEJ 100

void pamiec_przydzial(const struct c1_komunikat *m)
{
    przydzial[m->obiekt].uzywa = m->a, przydzial[m->obiekt].moze = m->b, przydzial[m->obiekt].fokus = m->c;
}

void pamiec_fokus(void)
{
    static int wyslana = -1;
    int a = aktywna_aplikacja(), z = a > C1_APL_MAKS ? a - C1_APL_MAKS : 0;
    if (z == wyslana)
        return;
    wyslana = z;
    do_nadzorcy(c1_komunikat_nowy(C1_KOM_STREFA_FOKUS, 0, z, 0, 0, 0, 0));
}

static int32_t wys(void)
{
    return LISTA_Y + n * WIERSZ + 8 + DOL;
}

static struct c1_przycisk zamknij(int i)
{
    return (struct c1_przycisk){ SZER - PAD - PRZ_W, LISTA_Y + i * WIERSZ + 2, PRZ_W, PRZ_H, T("Zamknij"), C1_PRZ_ZWYKLY };
}

static void pozniej(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *w = c1_tekst_szer(C1_CZ_TEKST, T("Później")) + 24, *h = 32;
    *x = SZER - 8 - *w, *y = wys() - 38;
}

static const char *nazwa(int z) /* a browser's session: its name; another zone: its title */
{
    return nazwa_sesji(z)[0] ? nazwa_sesji(z) : c1_t(aplikacje[POZYCJA_STREFY(z)].nazwa);
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y)
{
    int32_t h = wys(), px, py, pw, ph;
    char b[24];
    c1_cien(o, (float)x, (float)y, SZER, (float)h, 16, 4, 16, 60);
    c1_zaokraglony(o, (float)x, (float)y, SZER, (float)h, 16, c1_kolor(m->tlo, m->panel_alfa));
    c1_obrys(o, (float)x, (float)y, SZER, (float)h, 16, 1.0f, c1_kolor(m->tekst, 22));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + PAD, y + 34, T("Mało pamięci"), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, x + PAD, y + 56, T("Komputerowi kończy się pamięć. Zamknij kartę albo"), c1_kolor(m->tekst2, 255), 0);
    c1_tekst(o, C1_CZ_MALA, x + PAD, y + 74, T("całą sesję, której nie potrzebujesz."), c1_kolor(m->tekst2, 255), 0);
    for (int i = 0; i < n; i++) {
        struct c1_przycisk p = zamknij(i);
        int32_t ry = y + LISTA_Y + i * WIERSZ;
        c1_kolo(o, (float)x + PAD + 8, (float)ry + 16, 5, c1_kolor(c1_strefa(nr[i])->kolor, 255));
        c1_tekst(o, C1_CZ_TEKST_MOCNA, x + PAD + 22, ry + 21, nazwa(nr[i]), c1_kolor(m->tekst, 255), 104);
        c1_pamiec_tekst(b, sizeof b, przydzial[nr[i]].uzywa);
        c1_tekst(o, C1_CZ_MALA, x + 150, ry + 21, b, c1_kolor(m->tekst2, 255), 0);
        if (przydzial[nr[i]].fokus)
            c1_tekst(o, C1_CZ_MALA, x + 214, ry + 21, T("w oknie"), c1_kolor(m->tekst3, 255), 0);
        p.x += x, p.y += y;
        c1_przycisk(o, m, &p, C1_CZ_MALA, hover == i, 1);
    }
    c1_prostokat(o, x + 16, y + h - DOL + 8, SZER - 32, 1, c1_kolor(m->tekst, 22));
    pozniej(&px, &py, &pw, &ph);
    if (hover == POZNIEJ)
        c1_zaokraglony(o, (float)(x + px), (float)(y + py), (float)pw, (float)ph, 8, c1_kolor(m->najechanie, 255));
    c1_tekst(o, C1_CZ_TEKST, x + px + 12, y + py + 22, T("Później"), c1_kolor(m->tekst2, 255), 0);
}

/* The tests click by this line. */
static void loguj(int32_t x, int32_t y)
{
    char buf[240];
    size_t d = 0;
    int32_t px, py, pw, ph;
    for (int i = 0; i < n && d < sizeof buf - 48; i++) {
        struct c1_przycisk p = zamknij(i);
        /* c1: napis do logu */
        d += (size_t)snprintf(buf + d, sizeof buf - d, "sesja %d (%d MiB) Zamknij %d,%d; ", nr[i],
                              (int)przydzial[nr[i]].uzywa, x + p.x + p.w / 2, y + p.y + p.h / 2);
    }
    pozniej(&px, &py, &pw, &ph);
    c1_log(TAG, "okienko (mało pamięci): %sPóźniej %d,%d", buf, x + px + pw / 2, y + py + ph / 2);
}

static int pod(int32_t x, int32_t y)
{
    int32_t px, py, pw, ph;
    for (int i = 0; i < n; i++) {
        struct c1_przycisk p = zamknij(i);
        if (c1_przycisk_pod(&p, 1, x, y) == 0)
            return i;
    }
    pozniej(&px, &py, &pw, &ph);
    return x >= px && x < px + pw && y >= py && y < py + ph ? POZNIEJ : -1;
}

static void wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    int w = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(x, y);
    if (w != hover) {
        hover = w;
        kontekst.brudna = 1;
    }
    if (rodzaj == C1_WSK_WCISNIECIE && (x < 0 || y < 0 || x >= SZER || y >= wys())) {
        kontekst_zamknij();
        return;
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk != C1_PRZYCISK_LEWY || w < 0)
        return;
    kontekst_zamknij();
    if (w == POZNIEJ) {
        c1_log(TAG, "okienko (mało pamięci): Później");
    } else {
        c1_log(TAG, "okienko (mało pamięci): zamykam sesję %d", nr[w]);
        zamknij_aplikacje(POZYCJA_STREFY(nr[w]));
    }
}

static const struct okienko_wlasne okienko = { rysuj, loguj, wskaznik, NULL, 0 };

void pamiec_malo(const struct c1_komunikat *m)
{
    n = 0;
    for (int z = 1; z <= C1_STREFY_MAKS; z++)
        if (((m->b >> (z - 1)) & 1) && c1_strefa(z)->okno && n < WIERSZE) /* a window the user can close */
            nr[n++] = z;
    hover = -1;
    c1_log(TAG, "mało pamięci (C1 ma %d MiB): okienko", (int)m->a);
    kontekst_wlasne(&okienko, 0, (k.szer_ekranu - SZER) / 2, k.wys_ekranu / 3);
}
