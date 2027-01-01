/* C1 Podgląd — native application: a picture in its own window (0.8.2 step 4, ADR 0037). A double click on a picture
 * in Pliki or on the desktop opens it here; ← / → show the previous / next picture of its folder in the order of Pliki
 * ("3 z 27"), R turns the view (not the file), Delete puts the picture in Kosz (the owner's decision D2), "Ustaw jako
 * tapetę" as in Pliki, "Otwórz…" (Ctrl+O) the file picker with pictures only. The look: sketch A (docs/WYGLAD.md) — the
 * frame in the colours of the theme, the picture on a dark background, a bar at the bottom.
 * Trust boundary: the picture files are hostile — Podgląd never decodes them (a dekoder in its own sandbox does,
 * obraz.c); skarbiec lets it see only the pictures of the folders the user opened in it, read only (dane.c).
 * Sandbox: UID 208, like every application (c1_uslugi.h): memfd for the window, no paths; channels from nadzorca:
 * fd 4 skarbiec, fd 5 the file to open, fd 6 a dekoder. Documentation: docs/komponenty/aplikacje.md. */
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_data.h"
#include "c1_jezyk.h"
#include "c1_klawiatura.h"
#include "c1_liczba.h"
#include "c1_log.h"
#include "c1_opis_klient.h"
#include "c1_uslugi.h"
#include "kolejnosc.h"
#include "podglad.h"

struct c1_apl apl;

enum { B_POPRZEDNIE, B_NASTEPNE, B_MNIEJ, B_WIECEJ, B_OTWORZ, B_OBROC, B_TAPETA, B_KOSZ, N_PRZYCISKOW };
static struct c1_przycisk przyciski[N_PRZYCISKOW];
static int nad = -1, wcisniety = -1;
static struct {
    int jest;
    int32_t x, y;
} ciagniecie; /* the zoomed-in picture is being dragged: where the pointer was */

/* The floating bar (sketch C): ‹ "3 z 27" › | − + | Otwórz… Obróć Ustaw jako tapetę Do Kosza, centred at the bottom.
 * Its items are drawn and clicked from the same rectangles (c1_przycisk_pod). */
#define STRZALKA_W 36 /* a round button in the bar (‹ › − +) */
#define LICZNIK_W 72  /* "3 z 27" */
#define ODSTEP 16     /* the gap with a line between the groups */
static int32_t pasek_x, pasek_w;

static int w_jezyku; /* 0.28.0: the widths are of the texts in this language */
static int32_t w_szer, w_wys; /* 0.30.2: the bar is laid out for a window of this size */

static void uklad(void)
{
    static const char *const etykiety[] = { TS("Otwórz…"), TS("Obróć"), TS("Ustaw jako tapetę"), TS("Do Kosza") };
    int32_t w[4], suma = 8 + STRZALKA_W + LICZNIK_W + STRZALKA_W + ODSTEP + 2 * STRZALKA_W + ODSTEP + 8, x;
    for (int i = 0; i < 4; i++) {
        w[i] = c1_tekst_szer(C1_CZ_MALA_MOCNA, c1_t(etykiety[i])) + 28;
        suma += w[i];
    }
    pasek_w = suma;
    pasek_x = (SZER - suma) / 2;
    x = pasek_x + 8;
    w_jezyku = c1_jezyk();
    w_szer = SZER, w_wys = WYS;
    przyciski[B_POPRZEDNIE] = (struct c1_przycisk){ x, PASEK_Y, STRZALKA_W, PASEK_H, "", C1_PRZ_CICHY };
    x += STRZALKA_W + LICZNIK_W;
    przyciski[B_NASTEPNE] = (struct c1_przycisk){ x, PASEK_Y, STRZALKA_W, PASEK_H, "", C1_PRZ_CICHY };
    x += STRZALKA_W + ODSTEP;
    przyciski[B_MNIEJ] = (struct c1_przycisk){ x, PASEK_Y, STRZALKA_W, PASEK_H, "", C1_PRZ_CICHY };
    przyciski[B_WIECEJ] = (struct c1_przycisk){ x + STRZALKA_W, PASEK_Y, STRZALKA_W, PASEK_H, "", C1_PRZ_CICHY };
    x += 2 * STRZALKA_W + ODSTEP;
    for (int i = 0; i < 4; i++) {
        przyciski[B_OTWORZ + i] = (struct c1_przycisk){ x, PASEK_Y, w[i], PASEK_H, c1_t(etykiety[i]), C1_PRZ_CICHY };
        x += w[i];
    }
    /* the tests click by this line: the centres of the buttons and of the picture */
    c1_log(TAG, "układ: poprzednie %d,%d następne %d,%d otwórz %d,%d obróć %d,%d tapeta %d,%d kosz %d,%d zdjęcie %d,%d "
                "mniej %d,%d więcej %d,%d",
#define SRODEK(b) przyciski[b].x + przyciski[b].w / 2, przyciski[b].y + przyciski[b].h / 2
           SRODEK(B_POPRZEDNIE), SRODEK(B_NASTEPNE), SRODEK(B_OTWORZ), SRODEK(B_OBROC), SRODEK(B_TAPETA), SRODEK(B_KOSZ),
           OBSZAR_X + OBSZAR_W / 2, OBSZAR_Y + OBSZAR_H / 2, SRODEK(B_MNIEJ), SRODEK(B_WIECEJ));
#undef SRODEK
}

static int dostepny(int b)
{
    switch (b) {
    case B_POPRZEDNIE:
    case B_NASTEPNE:
        return n_zdjec > 1 && pozycja >= 0;
    case B_MNIEJ:
    case B_WIECEJ:
        return obraz_gotowy(biezace()) && widok_mozna(b == B_WIECEJ ? 1 : -1);
    case B_OTWORZ:
        return apl.kanaly[KANAL_SKARBIEC].fd >= 0;
    case B_KOSZ:
        return biezace() != NULL && !z_pendrive(); /* a USB stick is only read here */
    default:
        return biezace() != NULL;
    }
}

static void wykonaj(int b)
{
    if (!dostepny(b))
        return;
    switch (b) {
    case B_POPRZEDNIE:
    case B_NASTEPNE:
        pokaz(kol_krok(pozycja, n_zdjec, b == B_NASTEPNE ? 1 : -1));
        break;
    case B_MNIEJ:
    case B_WIECEJ:
        widok_powieksz(b == B_WIECEJ ? 1 : -1);
        break;
    case B_OTWORZ:
        wybierz();
        break;
    case B_OBROC:
        if (obraz_gotowy(biezace()))
            widok_obroc();
        break;
    case B_TAPETA:
        obraz_tapeta(biezace());
        break;
    default:
        do_kosza();
        break;
    }
    c1_apl_odswiez(&apl);
}

/* ---- drawing ---- */

#define BIALY 0xffffffu
#define PIGULKA 0x1f1e1cu /* the bar and the labels over the picture: dark, a little see-through */
#define TLO 0x1c1b19u     /* the dark area under the picture */

static void szewron(struct c1_obraz *o, float cx, float cy, int w_lewo, uint32_t kolor)
{
    float d = w_lewo ? 3.0f : -3.0f;
    c1_kreska(o, cx + d, cy - 6, cx - d, cy, 2.0f, kolor);
    c1_kreska(o, cx - d, cy, cx + d, cy + 6, 2.0f, kolor);
}

static void plus_minus(struct c1_obraz *o, float cx, float cy, int plus, uint32_t kolor)
{
    c1_kreska(o, cx - 6, cy, cx + 6, cy, 2.0f, kolor);
    if (plus)
        c1_kreska(o, cx, cy - 6, cx, cy + 6, 2.0f, kolor);
}

/* "Zachód.jpg · 4000 × 2667 · 2,4 MB · 10.11.2026 18:42 · z pendrive'a" (the size of the photo once dekoder told it). */
static void szczegoly(const struct c1_dok_wpis *w, int32_t zw, int32_t zh, char *t, size_t n)
{
    char rozmiar[32], data[32], wymiary[32] = "";
    c1_rozmiar_tekst(w->rozmiar, rozmiar, sizeof rozmiar);
    c1_data_tekst(w->zmieniono, data, sizeof data);
    if (zw > 0)
        snprintf(wymiary, sizeof wymiary, "%d × %d  ·  ", (int)zw, (int)zh);
    snprintf(t, n, "%s  ·  %s%s  ·  %s  ·  %s", w->nazwa, wymiary, rozmiar, data, c1_t(c1_poch_nazwa(w->pochodzenie)));
}

/* A label over the picture: white text on a dark rounded strip, left at x (centred when x < 0), baseline y + 18. */
static void etykieta(struct c1_obraz *o, int32_t x, int32_t y, const char *t, uint32_t kolor)
{
    int32_t w = c1_tekst_szer(C1_CZ_MALA, t) + 24;
    if (w > SZER - 32)
        w = SZER - 32;
    if (x < 0)
        x = (SZER - w) / 2;
    c1_zaokraglony(o, (float)x, (float)y, (float)w, 26, 13, c1_kolor(PIGULKA, 200));
    c1_tekst(o, C1_CZ_MALA, x + 12, y + 18, t, c1_kolor(kolor, 235), w - 24);
}

static void pasek(struct c1_obraz *o, const struct c1_motyw *m)
{
    /* the round ones have no label: their names in the screen's description (ADR 0045) */
    /* c1: opis ekranu */
    static const char *const okragle[] = { "Poprzednie zdjęcie", "Następne zdjęcie", "Pomniejsz", "Powiększ" };
    char t[24];
    const struct c1_przycisk *l = &przyciski[B_POPRZEDNIE], *p = &przyciski[B_NASTEPNE];
    c1_zaokraglony(o, (float)pasek_x, (float)PASEK_Y, (float)pasek_w, PASEK_H, PASEK_H / 2.0f, c1_kolor(PIGULKA, 215));
    for (int i = 0; i < N_PRZYCISKOW; i++) {
        const struct c1_przycisk *b = &przyciski[i];
        int okragly = i <= B_WIECEJ, jest = dostepny(i);
        uint32_t a = jest ? 235 : 90;
        c1_el(C1_EL_PRZYCISK, okragly ? okragle[i] : b->etykieta, b->x, b->y, b->w, b->h, jest ? 0 : C1_EL_NIEDOSTEPNY);
        if (okragly) {
            float cx = (float)b->x + (float)b->w / 2, cy = (float)PASEK_Y + PASEK_H / 2.0f;
            c1_kolo(o, cx, cy, 15, c1_kolor(BIALY, nad == i && jest ? 50 : 28));
            if (i <= B_NASTEPNE)
                szewron(o, cx, cy, i == B_POPRZEDNIE, c1_kolor(BIALY, a));
            else
                plus_minus(o, cx, cy, i == B_WIECEJ, c1_kolor(BIALY, a));
            continue;
        }
        if (nad == i && jest)
            c1_zaokraglony(o, (float)b->x + 2, (float)(PASEK_Y + 6), (float)b->w - 4, PASEK_H - 12, 16, c1_kolor(BIALY, 28));
        c1_tekst(o, C1_CZ_MALA_MOCNA, b->x + 14, PASEK_Y + 27, b->etykieta,
                 c1_kolor(i == B_KOSZ ? C1_TERAKOTA_JASNA : BIALY, a), 0);
    }
    kol_tekst(pozycja, n_zdjec, t, sizeof t);
    if (t[0] == '\0')
        snprintf(t, sizeof t, "–");
    c1_tekst(o, C1_CZ_MALA_MOCNA, l->x + l->w + (p->x - l->x - l->w - c1_tekst_szer(C1_CZ_MALA_MOCNA, t)) / 2, PASEK_Y + 27,
             t, c1_kolor(BIALY, 235), LICZNIK_W);
    c1_prostokat(o, p->x + p->w + ODSTEP / 2, PASEK_Y + 10, 1, PASEK_H - 20, c1_kolor(BIALY, 60));
    p = &przyciski[B_WIECEJ];
    c1_prostokat(o, p->x + p->w + ODSTEP / 2, PASEK_Y + 10, 1, PASEK_H - 20, c1_kolor(BIALY, 60));
    (void)m;
}

/* The dark area under the title, with the window's rounded corners at the bottom; under an opaque picture it would be
 * covered anyway, so only around it (0.8.5 step 2: less work in every frame of zooming and dragging). */
static void tlo(struct c1_obraz *o, const struct c1_dok_wpis *w)
{
    const uint32_t c = c1_kolor(TLO, 255);
    const int32_t dol = WYS - 2 * C1_OKNO_PROMIEN; /* from here down: the rounded bottom, never under the picture */
    int32_t x, y, pw, ph;
    if (w == NULL || !obraz_gotowy(w) || !widok_prostokat(&x, &y, &pw, &ph)) {
        x = y = pw = ph = 0;
        c1_prostokat(o, 1, C1_OKNO_TYTUL, SZER - 2, dol - C1_OKNO_TYTUL, c);
    } else {
        c1_prostokat(o, 1, C1_OKNO_TYTUL, SZER - 2, y - C1_OKNO_TYTUL, c);
        c1_prostokat(o, 1, y, x - 1, ph, c);
        c1_prostokat(o, x + pw, y, SZER - 1 - x - pw, ph, c);
        c1_prostokat(o, 1, y + ph, SZER - 2, dol - y - ph, c);
    }
    c1_zaokraglony(o, 1, (float)dol - C1_OKNO_PROMIEN, (float)(SZER - 2), (float)(WYS - 1 - dol + C1_OKNO_PROMIEN), C1_OKNO_PROMIEN - 1, c);
    c1_prostokat(o, 1, dol - C1_OKNO_PROMIEN, SZER - 2, C1_OKNO_PROMIEN, c);
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    const struct c1_dok_wpis *w = biezace();
    char t[C1_DOK_NAZWA + 160];
    int32_t zw, zh, sx = OBSZAR_X + OBSZAR_W / 2, sy = OBSZAR_Y + OBSZAR_H / 2;
    if (w_jezyku != c1_jezyk() || w_szer != SZER || w_wys != WYS)
        uklad();
    tlo(o, w);
    obraz_rysuj(o, m, w, &zw, &zh);
    if (w == NULL) { /* started from the Start menu, or everything went to Kosz */
        const char *e = T("Otwórz zdjęcie z Plików albo przyciskiem „Otwórz…” (Ctrl+O).");
        c1_ikona(o, C1_IK_OBRAZ, (float)sx - 24, (float)sy - 56, 48, c1_kolor(0xaba79f, 255));
        c1_tekst(o, C1_CZ_TEKST, sx - c1_tekst_szer(C1_CZ_TEKST, e) / 2, sy + 24, e, c1_kolor(0xeeebe5, 255), OBSZAR_W - 32);
    } else {
        szczegoly(w, zw, zh, t, sizeof t);
        etykieta(o, 16, C1_OKNO_TYTUL + 14, t, BIALY);
    }
    if (komunikat != NULL || tapeta_stan != NULL)
        etykieta(o, -1, PASEK_Y - 38, komunikat != NULL ? komunikat : tapeta_stan, komunikat != NULL ? C1_TERAKOTA_JASNA : BIALY);
    pasek(o, m);
}

/* ---- the mouse and the keys ---- */

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int p = rodzaj == C1_WSK_WYJSCIE ? -1 : c1_przycisk_pod(przyciski, N_PRZYCISKOW, x, y);
    if (p != nad) {
        nad = p;
        c1_apl_odswiez(&apl);
    }
    if (rodzaj == C1_WSK_RUCH && ciagniecie.jest) { /* the zoomed-in picture follows the pointer */
        widok_przesun(x - ciagniecie.x, y - ciagniecie.y);
        ciagniecie.x = x;
        ciagniecie.y = y;
        c1_apl_odswiez(&apl);
    }
    if (rodzaj == C1_WSK_WYJSCIE || (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY))
        ciagniecie.jest = 0;
    if (przycisk != C1_PRZYCISK_LEWY)
        return;
    if (rodzaj == C1_WSK_WCISNIECIE) {
        wcisniety = p;
        ciagniecie.jest = p < 0 && widok_powiekszony(); /* on the picture, not on the bar */
        ciagniecie.x = x;
        ciagniecie.y = y;
    } else if (rodzaj == C1_WSK_PUSZCZENIE) {
        if (p >= 0 && p == wcisniety)
            wykonaj(p);
        wcisniety = -1;
    }
}

/* The wheel zooms at the pointer (0.30.0); two fingers move a zoomed-in picture as if dragged the other way (a notch =
 * 60 px), a fitted one stays (the arrows and the bar change the picture). */
static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    if (apl.zrodlo_przewijania == C1_PRZEWIN_KOLKO && dy != 0) {
        if (obraz_gotowy(biezace()))
            widok_kolko(x, y, -(double)dy / C1_PRZEWIN_ZABEK);
        c1_apl_odswiez(&apl);
        return;
    }
    if (!widok_powiekszony())
        return;
    widok_przesun(-dx / 2, -dy / 2);
    c1_apl_odswiez(&apl);
}

static void szczypanie(int faza, int32_t x, int32_t y, int32_t skala)
{
    if (!obraz_gotowy(biezace()))
        return;
    widok_szczypanie(faza, x, y, (double)skala / C1_SZCZYP_JEDEN);
    c1_apl_odswiez(&apl);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (wartosc == 0)
        return;
    if (kod == KEY_O && (mody & C1_MOD_CTRL)) {
        wykonaj(B_OTWORZ);
        return;
    }
    if (mody & (C1_MOD_CTRL | C1_MOD_ALT))
        return;
    switch (kod) {
    case KEY_LEFT: wykonaj(B_POPRZEDNIE); break;
    case KEY_RIGHT: wykonaj(B_NASTEPNE); break;
    case KEY_HOME: if (n_zdjec > 0) pokaz(0); break;
    case KEY_END: if (n_zdjec > 0) pokaz(n_zdjec - 1); break;
    case KEY_R: wykonaj(B_OBROC); break;
    case KEY_DELETE: wykonaj(B_KOSZ); break;
    case KEY_EQUAL: /* "+" without Shift too, as in other systems */
    case KEY_KPPLUS: wykonaj(B_WIECEJ); break;
    case KEY_MINUS:
    case KEY_KPMINUS: wykonaj(B_MNIEJ); break;
    case KEY_0:
    case KEY_KP0: if (obraz_gotowy(biezace())) widok_powieksz(0); break;
    default: return;
    }
    c1_apl_odswiez(&apl);
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = C1_APL_PODGLAD;
    apl.szer = OKNO_SZER;
    apl.wys = OKNO_WYS;
    apl.elastyczne = 1;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.szczypanie = szczypanie;
    apl.zegar = obraz_zegar;
    uklad();
    dane_start();
    obraz_start();
    apl.kanaly[KANAL_NADZORCA].fd = FD_NADZORCA;
    apl.kanaly[KANAL_NADZORCA].dane = obraz_nadzorca;
    c1_apl_uruchom(&apl);
}
