/* C1 Pliki — drawing: the list of the place shown (name, date, size), the details on the right (what the file
 * is, where it came from, the start of a text) and the footer (count, a message, a question). Part of Pliki
 * (pliki.h). */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "c1_data.h"
#include "c1_grafika.h"
#include "c1_jezyk.h"
#include "c1_liczba.h"
#include "c1_opis_klient.h"
#include "pliki.h"

#define KOL_DATA (LISTA_X + LISTA_W - 236) /* column x of the date */
#define KOL_ROZM (LISTA_X + LISTA_W - 76)  /* column x of the size */

enum c1_ikona ikona_wpisu(const struct c1_dok_wpis *w)
{
#define X_IKONA(n, nr, opis, ik, ...) case nr: return C1_IK_##ik;
    if (w->rodzaj == C1_DOK_FOLDER)
        return C1_IK_FOLDER;
    switch (w->typ) {
        C1_TYPY(X_IKONA)
    default:
        return C1_IK_PLIK;
    }
#undef X_IKONA
}

/* The rename field over the name of row `y`: the typed text with a caret at its end. */
static void pole_nazwy(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    int32_t x = LISTA_X + 40, w = KOL_DATA - x - 12, tw;
    c1_zaokraglony(o, (float)x - 6, (float)y + 3, (float)w, WIERSZ - 6, 6, c1_kolor(m->pole, 255));
    c1_obrys(o, (float)x - 6, (float)y + 3, (float)w, WIERSZ - 6, 6, 1.5f, c1_kolor(m->akcent, 255));
    if (edycja.calosc) /* the whole name selected */
        c1_zaokraglony(o, (float)x - 2, (float)y + 7,
                       (float)(c1_tekst_szer(C1_CZ_TEKST, edycja.t) < w - 16 ? c1_tekst_szer(C1_CZ_TEKST, edycja.t) : w - 16) + 4,
                       WIERSZ - 14, 3, c1_kolor(m->akcent, 70));
    tw = c1_tekst(o, C1_CZ_TEKST, x, y + 21, edycja.t, c1_kolor(m->tekst, 255), w - 16);
    c1_prostokat(o, x + tw + 1, y + 8, 1, WIERSZ - 16, c1_kolor(m->tekst, 255));
}

void rysuj_cel(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h)
{
    c1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, 8, c1_kolor(m->akcent, 34));
    c1_obrys(o, (float)x, (float)y, (float)w, (float)h, 8, 1.5f, c1_kolor(m->akcent, 255));
}

static void wiersz(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_dok_wpis *w, int32_t y, int nr)
{
    char buf[40];
    int zazn_tu = c1_zazn_jest(&zazn, w->id), alfa = zazn_tu && przec_trwa() ? 110 : 255; /* dragged: dimmed */
    uint32_t kolor = c1_kolor(m->tekst, (uint32_t)alfa);
    if (przec_cel_wiersz(nr))
        rysuj_cel(o, m, LISTA_X, y + 1, LISTA_W, WIERSZ - 2);
    else if (zazn_tu || nr == najechany)
        c1_zaokraglony(o, LISTA_X, (float)y + 1, (float)LISTA_W, WIERSZ - 2, 6, c1_kolor(zazn_tu ? m->zaznaczenie : m->najechanie, 255));
    if (zazn_tu && zazn.n > 1) /* many selected: a bar in the accent colour (the sketch) */
        c1_zaokraglony(o, LISTA_X, (float)y + 8, 3, WIERSZ - 16, 1.5f, c1_kolor(m->akcent, 255));
    c1_ikona(o, ikona_wpisu(w), LISTA_X + 10, (float)y + 6, 20,
             w->rodzaj == C1_DOK_FOLDER ? c1_kolor(m->akcent_tekst, (uint32_t)alfa) : c1_kolor(m->tekst2, (uint32_t)alfa));
    if (w->id == edycja.id)
        pole_nazwy(o, m, y);
    else
        c1_tekst(o, C1_CZ_TEKST, LISTA_X + 40, y + 21, w->nazwa, kolor, KOL_DATA - LISTA_X - 52);
    /* c1: opis ekranu */
    snprintf(buf, sizeof buf, "wiersz %d", nr + 1); /* never the name (ADR 0045) */
    c1_el(C1_EL_WIERSZ, buf, LISTA_X, y, LISTA_W, WIERSZ, zazn_tu ? C1_EL_WYBRANY : 0);
    c1_el(C1_EL_ZMIENNE, "data", KOL_DATA, y, KOL_ROZM - KOL_DATA - 8, WIERSZ, 0); /* the date of today's test */
    c1_data_tekst(tu.kosz ? w->kosz : w->zmieniono, buf, sizeof buf);
    c1_tekst(o, C1_CZ_MALA, KOL_DATA, y + 20, buf, c1_kolor(m->tekst2, (uint32_t)alfa), 0);
    if (w->rodzaj == C1_DOK_PLIK) {
        c1_rozmiar_tekst(w->rozmiar, buf, sizeof buf);
        c1_tekst(o, C1_CZ_MALA, KOL_ROZM + 64 - c1_tekst_szer(C1_CZ_MALA, buf), y + 20, buf, c1_kolor(m->tekst2, (uint32_t)alfa), 0);
    }
}

static uint32_t mieszaj(uint32_t a, uint32_t b, unsigned t) /* a·(255−t) + b·t, 0xRRGGBB */
{
    uint32_t wy = 0;
    for (int k = 0; k < 24; k += 8)
        wy |= ((((a >> k) & 255) * (255 - t) + ((b >> k) & 255) * t) / 255) << k;
    return wy;
}

/* An empty place (0.10.7 step 3): the mark „Warstwy” in greys and what it is, in the middle of the list; in a folder
 * of the user's "Nowy folder" under them (przycisk_pustego, drawn in main.c). */
static void pusto(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *t = tu.kosz ? T("Kosz jest pusty") : T("Ten folder jest pusty");
    const uint32_t szare[3] = { m->tekst3, mieszaj(m->tlo, m->tekst3, 170), mieszaj(m->tlo, m->tekst3, 100) };
    c1_rysuj_znak_barwy(o, LISTA_X + (float)LISTA_W / 2.0f, WIERSZE_Y + 100, PUSTY_ZNAK, szare);
    c1_tekst(o, C1_CZ_TEKST, LISTA_X + (LISTA_W - c1_tekst_szer(C1_CZ_TEKST, t)) / 2, WIERSZE_Y + 176, t,
             c1_kolor(m->tekst2, 255), 0);
}

void rysuj_liste(struct c1_obraz *o, const struct c1_motyw *m)
{
    int i, w = wierszy_widac();
    int gotowa = tu.pendrive ? pen_stan() == PEN_GOTOWY : gotowe;
    c1_tekst(o, C1_CZ_MALA, LISTA_X + 40, NAGL_Y, T("Nazwa"), c1_kolor(m->tekst3, 255), 0);
    c1_tekst(o, C1_CZ_MALA, KOL_DATA, NAGL_Y, tu.kosz ? T("Usunięto") : T("Zmieniono"), c1_kolor(m->tekst3, 255), 0);
    c1_tekst(o, C1_CZ_MALA, KOL_ROZM + 64 - c1_tekst_szer(C1_CZ_MALA, T("Rozmiar")), NAGL_Y, T("Rozmiar"), c1_kolor(m->tekst3, 255), 0);
    c1_prostokat(o, LISTA_X, NAGL_Y + 6, LISTA_W, 1, c1_kolor(m->tekst, 20));
    if (gotowa && n_widok == 0)
        pusto(o, m);
    for (i = od_wiersza; i < n_widok && i < od_wiersza + w; i++)
        wiersz(o, m, wiersz_wpisu(i), WIERSZE_Y + (i - od_wiersza) * WIERSZ, i);
    if (przewijanie_potrzebne()) { /* two chevrons: up (more above) and down (more below) */
        float cy = (float)(apl.wys - STOPKA - PRZEWIJANIE / 2), cx = LISTA_X + (float)LISTA_W / 2.0f;
        uint32_t gora = c1_kolor(m->tekst2, od_wiersza > 0 ? 255 : 60);
        uint32_t dol = c1_kolor(m->tekst2, od_wiersza + w < n_widok ? 255 : 60);
        c1_kreska(o, cx - 34, cy + 3, cx - 28, cy - 3, 1.5f, gora);
        c1_kreska(o, cx - 28, cy - 3, cx - 22, cy + 3, 1.5f, gora);
        c1_kreska(o, cx + 22, cy - 3, cx + 28, cy + 3, 1.5f, dol);
        c1_kreska(o, cx + 28, cy + 3, cx + 34, cy - 3, 1.5f, dol);
    }
}

/* Text in the details, wrapped to their width (0.10.7 step 3: never cut), from baseline `y`; the baseline after it. */
struct zawijany {
    struct c1_obraz *o;
    enum c1_cz cz;
    int32_t y, linia;
    uint32_t kolor;
};

static void linia_szczegolow(const char *t, int nr, void *k)
{
    const struct zawijany *z = k;
    c1_tekst(z->o, z->cz, SZCZEGOLY_X + 16, z->y + nr * z->linia, t, z->kolor, SZCZEGOLY_W - 32);
}

static int32_t zawiniety(struct c1_obraz *o, enum c1_cz cz, int32_t y, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, cz, y, cz == C1_CZ_MALA ? 18 : 20, kolor };
    return y + c1_zawin(t, SZCZEGOLY_W - 32, cz, linia_szczegolow, &z) * z.linia;
}

/* Label and value, from `*y` down. */
static void cecha(struct c1_obraz *o, const struct c1_motyw *m, int32_t *y, const char *etykieta, const char *wartosc)
{
    c1_tekst(o, C1_CZ_MALA, SZCZEGOLY_X + 16, *y, etykieta, c1_kolor(m->tekst3, 255), 0);
    *y = zawiniety(o, C1_CZ_MALA, *y + 18, wartosc, c1_kolor(m->tekst, 255)) + 6;
}

/* A date or a count of days: changes from one test to the next (a changing place for the reference screenshots). */
static void cecha_czasu(struct c1_obraz *o, const struct c1_motyw *m, int32_t *y, const char *etykieta, const char *wartosc)
{
    c1_el(C1_EL_ZMIENNE, etykieta, SZCZEGOLY_X + 16, *y + 4, SZCZEGOLY_W - 32, 20, 0);
    cecha(o, m, y, etykieta, wartosc);
}

/* The start of a text file: lines cut to the width, as many as fit. */
static void poczatek_tekstu(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    char linia[160];
    uint32_t i = 0;
    int32_t dol = apl.wys - STOPKA - 16;
    c1_prostokat(o, SZCZEGOLY_X + 16, y - 14, SZCZEGOLY_W - 32, 1, c1_kolor(m->tekst, 20));
    while (i < poczatek_dl && y < dol) {
        uint32_t k = i, n;
        while (k < poczatek_dl && poczatek[k] != '\n')
            k++;
        n = k - i < sizeof linia - 1 ? k - i : (uint32_t)c1_utf8_poczatek(poczatek + i, sizeof linia - 1);
        memcpy(linia, poczatek + i, n);
        linia[n] = '\0';
        for (uint32_t j = 0; j < n; j++)
            if (linia[j] == '\t' || linia[j] == '\r')
                linia[j] = ' ';
        c1_tekst(o, C1_CZ_MALA, SZCZEGOLY_X + 16, y, linia, c1_kolor(m->tekst2, 255), SZCZEGOLY_W - 32);
        y += 18;
        i = k + 1;
    }
}

/* Many selected (0.8.2 step 6): how many, of which kind, how large together. */
static void szczegoly_wielu(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[64], t[32];
    int folderow = 0;
    uint64_t bajty = 0;
    int32_t y = SCIEZKA_Y + 90;
    for (int i = 0; i < zazn.n; i++) {
        const struct c1_dok_wpis *w = wpis_tu(zazn.id[i]);
        folderow += w != NULL && w->rodzaj == C1_DOK_FOLDER;
        bajty += w != NULL && w->rodzaj == C1_DOK_PLIK ? w->rozmiar : 0;
    }
    c1_ikona(o, C1_IK_PLIK, (float)(SZCZEGOLY_X + 16), SCIEZKA_Y + 18, 40, c1_kolor(m->tekst2, 255));
    snprintf(buf, sizeof buf, T("Zaznaczone: %d"), zazn.n);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, SZCZEGOLY_X + 16, SCIEZKA_Y + 88, buf, c1_kolor(m->tekst, 255), SZCZEGOLY_W - 32);
    y += 24;
    if (zazn.n > folderow) {
        snprintf(t, sizeof t, "%d", zazn.n - folderow);
        cecha(o, m, &y, T("Pliki"), t);
    }
    if (folderow > 0) {
        snprintf(t, sizeof t, "%d", folderow);
        cecha(o, m, &y, T("Foldery"), t);
    }
    if (zazn.n > folderow) {
        c1_rozmiar_tekst(bajty, buf, sizeof buf);
        cecha(o, m, &y, folderow > 0 ? T("Rozmiar plików") : T("Rozmiar razem"), buf);
    }
}

void rysuj_szczegoly(struct c1_obraz *o, const struct c1_motyw *m)
{
    const struct c1_dok_wpis *w = zaznaczony ? wpis_tu(zaznaczony) : NULL;
    char buf[64];
    int32_t y = SCIEZKA_Y + 112;
    c1_zaokraglony(o, (float)SZCZEGOLY_X, SCIEZKA_Y, SZCZEGOLY_W, (float)(apl.wys - SCIEZKA_Y - 12), 10, c1_kolor(m->pole, 255));
    if (zazn.n > 1) {
        szczegoly_wielu(o, m);
        return;
    }
    if (w == NULL) /* the selection's details are on their way */
        return;
    if (obraz_rysuj(o, m, w, SZCZEGOLY_X + 16, SCIEZKA_Y + 16) > 0) { /* a picture: the name under it, then its button */
        c1_tekst(o, C1_CZ_TEKST_MOCNA, SZCZEGOLY_X + 16, SCIEZKA_Y + 16 + MIN_H + 26, w->nazwa, c1_kolor(m->tekst, 255),
                 SZCZEGOLY_W - 32); /* one line: "Ustaw jako tapetę" is right under it */
        y = tu.kosz || !obraz_pliku(w) ? SCIEZKA_Y + 16 + MIN_H + 50 : SZCZEGOLY_TAPETA_Y + PRZYCISK_H + 26;
    } else {
        c1_ikona(o, ikona_wpisu(w), (float)(SZCZEGOLY_X + 16), SCIEZKA_Y + 18, 40, c1_kolor(m->tekst2, 255));
        y = zawiniety(o, C1_CZ_TEKST_MOCNA, SCIEZKA_Y + 88, w->nazwa, c1_kolor(m->tekst, 255)) + 4;
    }
    cecha(o, m, &y, T("Typ"), w->rodzaj == C1_DOK_FOLDER ? T("Folder") : c1_t(c1_typ_nazwa(w->typ)));
    if (w->rodzaj == C1_DOK_PLIK) {
        c1_rozmiar_tekst(w->rozmiar, buf, sizeof buf);
        cecha(o, m, &y, T("Rozmiar"), buf);
    }
    if (tu.kosz) {
        int64_t zostalo = (w->kosz + (int64_t)C1_KOSZ_DNI * 86400 - (int64_t)time(NULL) + 86399) / 86400; /* days begun */
        snprintf(buf, sizeof buf, T("za %d dni"), (int)(zostalo < 0 ? 0 : zostalo > C1_KOSZ_DNI ? C1_KOSZ_DNI : zostalo));
        cecha_czasu(o, m, &y, T("Usunięcie na zawsze"), buf);
    } else {
        c1_data_tekst(w->zmieniono, buf, sizeof buf);
        cecha_czasu(o, m, &y, T("Zmieniono"), w->zmieniono > 0 ? buf : T("nie wiadomo"));
    }
    if (!tu.pendrive) { /* a stick has no reliable creation time */
        c1_data_tekst(w->utworzono, buf, sizeof buf);
        cecha_czasu(o, m, &y, T("Utworzono"), buf);
    }
    cecha(o, m, &y, T("Pochodzenie"), c1_t(c1_poch_nazwa(w->pochodzenie)));
    if (c1_typ_tekstowy(w->typ) && poczatek_id == w->id && poczatek_dl > 0)
        poczatek_tekstu(o, m, y + 8);
}

void rysuj_stopke(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *inny = NULL; /* the stick, the wallpaper */
    char buf[96];
    struct c1_przycisk pz;
    int32_t y = apl.wys - 16;
    if (pytanie != PYT_BRAK) {
        if (pytanie == PYT_USUN && zazn.n > 1)
            snprintf(buf, sizeof buf, T("Usunąć na zawsze %d %s? Tego nie da się cofnąć."), zazn.n,
                     c1_odmiana(zazn.n, TS("element"), TS("elementy"), TS("elementów")));
        else
            snprintf(buf, sizeof buf, "%s", pytanie == PYT_USUN ? T("Usunąć na zawsze? Tego nie da się cofnąć.")
                                                                 : T("Opróżnić Kosz? Tego nie da się cofnąć."));
        c1_tekst(o, C1_CZ_TEKST_MOCNA, LISTA_X, y, buf, c1_kolor(m->akcent_tekst, 255), 0);
        return;
    }
    if (blad == NULL && zapis_trwa()) /* 0.30.0: a copy onto a stick, wherever Pliki are now */
        inny = zapis_stopka();
    else if (blad == NULL && tu.pendrive)
        inny = pendrive_stopka();
    else if (blad == NULL && tapeta_stan != NULL)
        inny = tapeta_stan;
    if (blad != NULL || inny != NULL) {
        c1_tekst(o, C1_CZ_MALA_MOCNA, LISTA_X, y, blad != NULL ? blad : inny, c1_kolor(m->akcent_tekst, 255),
                 LISTA_W - (zapis_przycisk(&pz) ? pz.w + 12 : 0));
        return;
    }
    if (!gotowe) {
        c1_tekst(o, C1_CZ_MALA, LISTA_X, y, T("Wczytywanie…"), c1_kolor(m->tekst3, 255), 0);
        return;
    }
    if (zazn.n > 1)
        snprintf(buf, sizeof buf, T("%d %s · zaznaczone %d"), n_widok, c1_odmiana(n_widok, TS("element"), TS("elementy"), TS("elementów")), zazn.n);
    else
        snprintf(buf, sizeof buf, "%d %s", n_widok, c1_odmiana(n_widok, TS("element"), TS("elementy"), TS("elementów")));
    if (tu.pendrive && !pen_zapis()) { /* NTFS: why there is no "Nowy folder" here */
        size_t d = strlen(buf);
        snprintf(buf + d, sizeof buf - d, T(" · %s, tylko do odczytu"), c1_pen_system(nosniki[tu.pendrive].system));
    }
    int32_t x = LISTA_X + c1_tekst(o, C1_CZ_MALA, LISTA_X, y, buf, c1_kolor(m->tekst3, 255), 0) + 24;
    if (malo_miejsca() && !tu.pendrive) { /* 0.8.1 step 3: Ustawienia → Informacje has the details */
        int32_t zostalo = miejsce_calosc - miejsce_zajete;
        snprintf(buf, sizeof buf, T("Mało miejsca na pliki: zostało %d MB z %d MB"), (int)zostalo, (int)miejsce_calosc);
        if (miejsce_calosc >= 1024)
            snprintf(buf, sizeof buf, T("Mało miejsca na pliki: zostało %d MB z %d%c%d GB"), (int)zostalo,
                     (int)(miejsce_calosc / 1024), c1_znak_dziesietny(), (int)(miejsce_calosc % 1024 * 10 / 1024));
        c1_tekst(o, C1_CZ_MALA_MOCNA, x < LISTA_X + 120 ? LISTA_X + 120 : x, y, buf, c1_kolor(m->akcent_tekst, 255),
                 LISTA_X + LISTA_W - (x < LISTA_X + 120 ? LISTA_X + 120 : x));
    }
}
