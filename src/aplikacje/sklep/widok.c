/* C1 Sklep — the look (the owner's D2: sketch B "Kafelki", 2026-11-29; 0.14.8: sketch A "dwa panele", the owner
 * 2026-12-03 after "nieintuicyjne"; 0.24.1: the owner 2026-12-19 "bardzo toporna" — a lighter look, the same layout of
 * two parts): on the left the title and the list of the applications — a row each (the icon in the application's colour,
 * the name, its state in a word; the chosen row raised, with the accent bar, as the badges of Zasoby), under it what the
 * Sklep knows of its catalog; on the right a card with the chosen application (karta.c). Over all, when asked, a question
 * (pytania.c). The layout is in sklep.h: drawing and clicks take the same rectangles (widok_pod). */
#include <stdio.h>
#include <string.h>

#include "c1_jezyk.h"
#include "c1_menu.h"
#include "c1_opis_klient.h"
#include "sklep.h"

int widok_kafelki(int *nr)
{
    int n = 0;
    for (int z = 1; z <= C1_STREFY_MAKS; z++)
        if (stany[z].znany && stany[z].stan != C1_SKLEP_BRAK)
            nr[n++] = z;
    return n;
}

/* The list of the applications in its part of the window, with the rows of now. */
static struct c1_przewijane *przewijana(int n)
{
    static struct c1_przewijane p;
    c1_przewijane_ustaw(&p, LEWA_X, LISTA_Y, LISTA_W, LISTA_WYS, n * (WIERSZ_H + WIERSZ_ODST) - WIERSZ_ODST);
    return &p;
}

int widok_przewin(int32_t x, int32_t y, int32_t d)
{
    int nr[C1_STREFY_MAKS + 1];
    struct c1_przewijane *p = przewijana(widok_kafelki(nr));
    return !pytanie && x < KARTA_X && c1_przewijane_y(p, y) >= 0 &&
           c1_przewijane_ruch(p, d, WIERSZ_H + WIERSZ_ODST);
}

/* The buttons now: of the question, or of the chosen application's card (always at AKCJA_Y); how many into p. */
static int przyciski(struct c1_przycisk *p, int *rodzaj)
{
    const struct sklep_stan *s = wybrana >= 1 && wybrana <= C1_STREFY_MAKS ? &stany[wybrana] : NULL;
    int n = 0;
    if (pytanie)
        return pytania_przyciski(p, rodzaj);
    if (s == NULL)
        return 0;
    if (s->stan == C1_SKLEP_DO_INSTALACJI) {
        p[n] = (struct c1_przycisk){ TX, AKCJA_Y, AKCJA_W, AKCJA_H, T("Zainstaluj"), C1_PRZ_GLOWNY };
        rodzaj[n++] = W_ZAINSTALUJ;
    } else if (s->stan == C1_SKLEP_ZAINSTALOWANA) {
        p[n] = (struct c1_przycisk){ TX, AKCJA_Y, AKCJA_W, AKCJA_H, T("Otwórz"), C1_PRZ_GLOWNY };
        rodzaj[n++] = W_OTWORZ;
        p[n] = (struct c1_przycisk){ TX + AKCJA_W + 8, AKCJA_Y, 96, AKCJA_H, T("Usuń"), C1_PRZ_ZWYKLY };
        rodzaj[n++] = W_USUN;
    }
    return n;
}

int widok_pod(int32_t x, int32_t y)
{
    struct c1_przycisk p[4];
    int rodzaj[4], n = przyciski(p, rodzaj), nr[C1_STREFY_MAKS + 1], k, i;
    i = c1_przycisk_pod(p, n, x, y);
    if (i >= 0)
        return rodzaj[i];
    if (pytanie)
        return pytania_pod(x, y);
    k = widok_kafelki(nr);
    y = c1_przewijane_y(przewijana(k), y);
    if (y < 0 || x < LEWA_X || x >= LEWA_X + LISTA_W || y % (WIERSZ_H + WIERSZ_ODST) >= WIERSZ_H)
        return -1;
    i = y / (WIERSZ_H + WIERSZ_ODST);
    return i < k ? W_KAFELEK + i : -1;
}

/* An application's icon: its sign on a circle in its colour (r: the diameter), as in the Start menu and on the bar. */
void ikona(struct c1_obraz *o, int nr, int32_t x, int32_t y, int32_t r)
{
    const struct c1_strefa_opis *z = c1_strefa(nr);
    c1_ikona_w_kole(o, (enum c1_ikona)z->ikona, (float)x, (float)y, (float)r, c1_kolor(z->kolor, 255));
}

/* The state of an application in a few words (in its row). */
static const char *slowo_stanu(const struct sklep_stan *s, char *t, size_t n)
{
    switch (s->stan) {
    case C1_SKLEP_DO_INSTALACJI: return T("Do pobrania");
    case C1_SKLEP_INNA_BAZA: return T("Czeka na nowszy C1");
    case C1_SKLEP_POBIERA: snprintf(t, n, T("Pobieram… %d %%"), (int)s->d); return t;
    case C1_SKLEP_ZAINSTALOWANA: return T("Zainstalowana");
    case C1_SKLEP_USUWA: return T("Usuwam…");
    default: return "";
    }
}

static void lista(struct c1_obraz *okno, const struct c1_motyw *m)
{
    int nr[C1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    struct c1_przewijane *p = przewijana(n);
    struct c1_obraz l = c1_przewijane_poczatek(okno, p), *o = &l;
    char t[32];
    for (int i = 0; i < n; i++) {
        int32_t x = LEWA_X, y = i * (WIERSZ_H + WIERSZ_ODST) - p->przes;
        if (y + WIERSZ_H <= 0 || y >= p->wys)
            continue;
        const struct sklep_stan *s = &stany[nr[i]];
        const char *nazwa = c1_t(c1_strefa(nr[i])->tytul);
        if (nr[i] == wybrana) {
            c1_zaokraglony(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, c1_kolor(m->pole, 255));
            c1_obrys(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, 1, c1_kolor(m->linia, 255));
            c1_zaokraglony(o, (float)x + 6, (float)y + 16, 3, WIERSZ_H - 32, 1.5f, c1_kolor(m->akcent, 255));
        } else if (najechany == W_KAFELEK + i) {
            c1_zaokraglony(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, c1_kolor(m->najechanie, 255));
        }
        ikona(o, nr[i], x + 18, y + 12, 36);
        c1_tekst(o, C1_CZ_TEKST_MOCNA, x + 66, y + 27, nazwa, c1_kolor(m->tekst, 255), LISTA_W - 78);
        c1_tekst(o, C1_CZ_MALA, x + 66, y + 46, slowo_stanu(s, t, sizeof t),
                 c1_kolor(s->stan == C1_SKLEP_ZAINSTALOWANA ? m->akcent_tekst : m->tekst3, 255), LISTA_W - 78);
        if (s->stan == C1_SKLEP_POBIERA)
            c1_el(C1_EL_ZMIENNE, "Postęp na liście", x + 66, y + 32, LISTA_W - 78, 20, 0);
        c1_el(C1_EL_KAFELEK, nazwa, x, y, LISTA_W, WIERSZ_H, nr[i] == wybrana ? C1_EL_WYBRANY : 0);
    }
    c1_przewijane_koniec(okno, m, p);
}

/* What the catalog's state says, under the list (or nothing). */
static const char *o_katalogu(void)
{
    if (!siec && katalog != C1_SKLEP_KAT_DOBRY)
        return T("Brak internetu") /* the owner 2026-12-02: just this */;
    return katalog == C1_SKLEP_KAT_SPRAWDZA ? T("Sprawdzam Sklep…")
           : katalog == C1_SKLEP_KAT_STARY  ? T("Spis Sklepu jest za stary.")
           : katalog == C1_SKLEP_KAT_BLAD   ? T("Nie udało się sprawdzić Sklepu.")
                                            : "";
}

static void stopka(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *t = o_katalogu();
    int32_t x = LEWA_X + 4, y = STOPKA_Y;
    if (!t[0])
        return;
    if (!siec) {
        c1_ikona(o, C1_IK_SIEC_BEZ_KABLA, (float)x, (float)y - 13, 16, c1_kolor(m->tekst3, 255));
        x += 24;
    }
    c1_tekst(o, C1_CZ_MALA, x, y, t, c1_kolor(m->tekst3, 255), LEWA_X + LISTA_W - x);
}

/* Wrapped text (never cut, 0.14.8: the owner saw the description cut) from baseline `y`; the baseline after it. */
struct zawijany {
    struct c1_obraz *o;
    enum c1_cz cz;
    int32_t x, y, w;
    uint32_t kolor;
    int srodkiem; /* each line centred in w */
};

static void linia_tekstu(const char *t, int nr, void *k)
{
    const struct zawijany *z = k;
    int32_t x = z->srodkiem ? z->x + (z->w - c1_tekst_szer(z->cz, t)) / 2 : z->x;
    c1_tekst(z->o, z->cz, x, z->y + nr * LINIA, t, z->kolor, z->w);
}

int32_t zawiniety(struct c1_obraz *o, enum c1_cz cz, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, cz, x, y, w, kolor, 0 };
    return y + c1_zawin(t, w, cz, linia_tekstu, &z) * LINIA;
}

int32_t zawiniety_srodkiem(struct c1_obraz *o, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, C1_CZ_MALA, x, y, w, kolor, 1 };
    return y + c1_zawin(t, w, C1_CZ_MALA, linia_tekstu, &z) * LINIA;
}

void widok_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    struct c1_przycisk p[4];
    int rodzaj[4], n;
    c1_tekst(o, C1_CZ_TYTUL, LEWA_X + 4, KARTA_Y + 26, T("Sklep"), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, LEWA_X + 4, KARTA_Y + 46, T("Każda aplikacja w swojej strefie"), c1_kolor(m->tekst3, 255),
             LISTA_W - 4);
    lista(o, m);
    stopka(o, m);
    /* 0.32.2 (the owner 2026-12-27: "żeby po prostu użytkownicy wiedzieli") — true of every row: the layers are files of
     * the repository's release (sklep_katalog.c); the application's own code: the word beside its version (karta.c) */
    zawiniety(o, C1_CZ_MALA, LEWA_X + 4, ZRODLO_Y, LISTA_W - 4,
              T("Aplikacje pochodzą z publicznego repozytorium C1 na GitHubie. C1 i Sklep są open source."),
              c1_kolor(m->tekst3, 255));
    if (wybrana >= 1 && wybrana <= C1_STREFY_MAKS && stany[wybrana].znany && stany[wybrana].stan != C1_SKLEP_BRAK)
        karta_rysuj(o, m);
    else
        pusta_karta(o, m);
    if (pytanie)
        pytania_rysuj(o, m);
    n = przyciski(p, rodzaj);
    for (int i = 0; i < n; i++)
        c1_przycisk(o, m, &p[i], C1_CZ_MALA_MOCNA, najechany == rodzaj[i], 1);
}
