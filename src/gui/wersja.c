/* C1 gui — the window "Nowa wersja C1 nie uruchomiła się" (0.10.5 step 1, S5; the look of D1's window "Jest nowa
 * wersja"): after an update A/B whose new version did not start, GRUB went back and nadzorca says so once (AB_NIEUDANA,
 * fd 5). "Pokaż w Ustawieniach" asks nadzorca to open Ustawienia → Aktualizacje (OTWORZ_AKTUALIZACJE), "Rozumiem"
 * closes it. Drawn on the panel of the right-click menu (kontekst.c: K_WLASNE), like "Mało pamięci". */
#include <stdio.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_manifest.h"

#define SZER 440
#define WYS 196
#define PAD 20
#define PRZ_Y (WYS - 48)
_Static_assert(SZER <= KONT_SZER && WYS <= KONT_WYS, "okienko w panelu");

static char zla[16], dziala[16];
static int hover = -1;

/* [0] Rozumiem (the main one, at the right), [1] Pokaż w Ustawieniach. */
static void przyciski(struct c1_przycisk p[2])
{
    static const char *const e[2] = { TS("Rozumiem"), TS("Pokaż w Ustawieniach") };
    int i;
    for (i = 0; i < 2; i++) {
        p[i].etykieta = c1_t(e[i]);
        p[i].w = c1_tekst_szer(C1_CZ_TEKST_MOCNA, p[i].etykieta) + 40;
        p[i].h = 36;
        p[i].y = PRZ_Y;
        p[i].styl = i == 0 ? C1_PRZ_GLOWNY : C1_PRZ_CICHY;
    }
    p[0].x = SZER - PAD - p[0].w;
    p[1].x = p[0].x - 12 - p[1].w;
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    char t[120];
    int i;
    c1_cien(o, (float)x, (float)y, SZER, WYS, 16, 4, 16, 60);
    c1_zaokraglony(o, (float)x, (float)y, SZER, WYS, 16, c1_kolor(m->tlo, m->panel_alfa));
    c1_obrys(o, (float)x, (float)y, SZER, WYS, 16, 1.0f, c1_kolor(m->tekst, 22));
    c1_ikona(o, C1_IK_AKTUALIZACJE, (float)x + PAD, (float)y + 20, 18, c1_kolor(m->akcent_tekst, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + PAD + 30, y + 34, T("Nowa wersja C1 nie uruchomiła się"), c1_kolor(m->tekst, 255), 0);
    if (zla[0])
        snprintf(t, sizeof t, T("C1 %s nie wystartowała na tym komputerze."), zla);
    else
        snprintf(t, sizeof t, T("Nowa wersja nie wystartowała na tym komputerze."));
    c1_tekst(o, C1_CZ_TEKST, x + PAD, y + 74, t, c1_kolor(m->tekst, 255), SZER - 2 * PAD);
    if (dziala[0])
        snprintf(t, sizeof t, T("Komputer sam wrócił do poprzedniej wersji (%s)."), dziala);
    else
        snprintf(t, sizeof t, T("Komputer sam wrócił do poprzedniej wersji."));
    c1_tekst(o, C1_CZ_MALA, x + PAD, y + 98, t, c1_kolor(m->tekst2, 255), SZER - 2 * PAD);
    c1_tekst(o, C1_CZ_MALA, x + PAD, y + 116, T("Nic nie zginęło."), c1_kolor(m->tekst2, 255), 0);
    c1_prostokat(o, x + 16, y + PRZ_Y - 12, SZER - 32, 1, c1_kolor(m->tekst, 22));
    przyciski(p);
    for (i = 0; i < 2; i++) {
        p[i].x += x;
        p[i].y += y;
        c1_przycisk(o, m, &p[i], C1_CZ_TEKST_MOCNA, hover == i, 1);
    }
}

/* The tests click by this line. */
static void loguj(int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    przyciski(p);
    c1_log(TAG, "okienko (nieudana próba nowej wersji): Rozumiem %d,%d; Pokaż w Ustawieniach %d,%d", x + p[0].x + p[0].w / 2,
           y + p[0].y + p[0].h / 2, x + p[1].x + p[1].w / 2, y + p[1].y + p[1].h / 2);
}

static void wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    int w;
    przyciski(p);
    w = rodzaj == C1_WSK_WYJSCIE ? -1 : c1_przycisk_pod(p, 2, x, y);
    if (w != hover) {
        hover = w;
        kontekst.brudna = 1;
    }
    if (rodzaj == C1_WSK_WCISNIECIE && (x < 0 || y < 0 || x >= SZER || y >= WYS)) {
        kontekst_zamknij(); /* as the other windows: Ustawienia → Aktualizacje says it too */
        return;
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk != C1_PRZYCISK_LEWY || w < 0)
        return;
    kontekst_zamknij();
    c1_log(TAG, "okienko (nieudana próba nowej wersji): %s", w == 0 ? "Rozumiem" : "Pokaż w Ustawieniach");
    if (w == 1)
        do_nadzorcy(c1_komunikat_nowy(C1_KOM_OTWORZ_AKTUALIZACJE, 0, 0, 0, 0, 0, 0));
}

static const struct okienko_wlasne okienko = { rysuj, loguj, wskaznik, NULL, 0 };

void wersja_nieudana(const struct c1_komunikat *m)
{
    zla[0] = dziala[0] = '\0';
    if (m->a > 0)
        c1_wersja_tekst((uint32_t)m->a, zla, sizeof zla);
    if (m->b > 0)
        c1_wersja_tekst((uint32_t)m->b, dziala, sizeof dziala);
    hover = -1;
    c1_log(TAG, "nieudana próba nowej wersji: okienko");
    kontekst_wlasne(&okienko, 0, (k.szer_ekranu - SZER) / 2, k.wys_ekranu / 3);
}
