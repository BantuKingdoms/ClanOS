/* C1 Zegar — the second clock (0.20.5, the owner's request): under the dial, a card with the time in a city the user
 * chooses from C1_MIASTA (c1_czas.h: a fixed offset and a summer time rule each — C1 has no time zone database), its
 * offset from UTC, the difference to C1's active time zone and whether it is already tomorrow there. Information only: C1
 * itself keeps the zone chosen in Ustawienia. The city changes with the two arrows of the card, ← and → on the
 * keyboard, the wheel over the card; skarbiec keeps it (object C1_OB_MIASTO: the city's key) ZAPIS_S after the last
 * change and when the window closes. The log names the city's key — C1's own text, never the user's. */
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_czas.h"
#include "c1_jezyk.h"
#include "c1_komunikat.h"
#include "c1_log.h"
#include "c1_opis_klient.h"
#include "c1_skarb_klient.h"
#include "c1_teraz.h"
#include "zegar.h"

#define ZAPIS_S 0.8 /* a burst of clicks is one save */
#define DOMYSLNE "londyn" /* c1: bez tłumaczenia — klucz miasta (c1_czas.h) */
#define KARTA_X 24
#define KARTA_Y 304
#define KARTA_W 492
#define KARTA_H 68
#define ETYKIETA_Y 292 /* the baseline of the card's label */
#define STRZALKA 32    /* the arrows: squares at both ends of the card */
#define TEKST_X 80     /* the city and its line */
#define CZAS_P 456     /* the right edge of its time */

/* The arrows have no label: their names in the screen's description (ADR 0045). */
/* c1: opis ekranu */
static const struct c1_przycisk strzalki[2] = {
    { KARTA_X + 12, KARTA_Y + (KARTA_H - STRZALKA) / 2, STRZALKA, STRZALKA, "Poprzednie miasto", C1_PRZ_NA_KARCIE },
    { KARTA_X + KARTA_W - 12 - STRZALKA, KARTA_Y + (KARTA_H - STRZALKA) / 2, STRZALKA, STRZALKA, "Następne miasto",
      C1_PRZ_NA_KARCIE },
};
static int miasto, najechana = -1;
static int32_t reszta_kolka;
static double zmiana; /* when the city changed and is not saved yet; 0: nothing waits */
static int bez_zapisu;

void drugi_wczytaj(void)
{
    char b[32];
    int tryb = -1, n = c1_skarb_czytaj(FD_SKARBIEC, C1_OB_MIASTO, b, sizeof b, 1000, &tryb), i;
    i = n > 0 ? c1_miasto_klucz(b, (size_t)n) : -1;
    miasto = i >= 0 ? i : c1_miasto_klucz(DOMYSLNE, strlen(DOMYSLNE));
    c1_log(TAG, "drugi zegar: %s (%s)", c1_miasta[miasto].klucz, i >= 0 ? "ze skarbca" : "domyślne miasto");
}

/* "6 godz. wcześniej", "4 godz. 30 min później", "ten sam czas" — the city's offset minus the active zone's. */
static void roznica_tekst(char *b, size_t n, int min)
{
    int a = min < 0 ? -min : min;
    const char *kiedy = min < 0 ? T("wcześniej") : T("później");
    if (min == 0)
        snprintf(b, n, T("ten sam czas"));
    else if (a < 60)
        snprintf(b, n, "%d min %s", a, kiedy);
    else if (a % 60 != 0)
        snprintf(b, n, T("%d godz. %d min %s"), a / 60, a % 60, kiedy);
    else
        snprintf(b, n, T("%d godz. %s"), a / 60, kiedy);
}

/* The day (days since the epoch) at utc for a place `odstep` minutes east of UTC. */
static int64_t dzien(int64_t utc, int odstep)
{
    int64_t s = utc + (int64_t)odstep * 60;
    return s >= 0 ? s / 86400 : (s - 86399) / 86400;
}

static void strzalka(struct c1_obraz *o, const struct c1_motyw *m, int i)
{
    const struct c1_przycisk *p = &strzalki[i];
    float cx = (float)p->x + (float)p->w / 2, cy = (float)p->y + (float)p->h / 2, kier = i == 0 ? 1.0f : -1.0f;
    uint32_t kolor = c1_kolor(m->tekst2, 255);
    c1_zaokraglony(o, (float)p->x, (float)p->y, (float)p->w, (float)p->h, 9, c1_kolor(m->tekst, najechana == i ? 26 : 12));
    c1_kreska(o, cx + 3 * kier, cy - 6, cx - 3 * kier, cy, 2, kolor);
    c1_kreska(o, cx - 3 * kier, cy, cx + 3 * kier, cy + 6, 2, kolor);
    c1_el(C1_EL_PRZYCISK, p->etykieta, p->x, p->y, p->w, p->h, 0);
}

void drugi_rysuj(struct c1_obraz *o, const struct c1_motyw *m, int64_t utc)
{
    struct c1_data d, lok;
    char czas[16], utc_t[16], roz[48], linia[80];
    int odstep = c1_czas_miasta(miasto, utc, &d), odstep_lok = c1_czas_lokalny(utc, &lok), w;
    int64_t dni = dzien(utc, odstep) - dzien(utc, odstep_lok);
    c1_tekst(o, C1_CZ_MALA, KARTA_X, ETYKIETA_Y, T("Drugi zegar"), c1_kolor(m->tekst3, 255), 0);
    c1_zaokraglony(o, KARTA_X, KARTA_Y, KARTA_W, KARTA_H, 12, c1_kolor(m->pole, 255));
    for (int i = 0; i < 2; i++)
        strzalka(o, m, i);
    snprintf(czas, sizeof czas, "%d:%02d", d.godzina, d.minuta);
    w = c1_tekst_szer(C1_CZ_TYTUL, czas);
    c1_tekst(o, C1_CZ_TYTUL, CZAS_P - w, KARTA_Y + 40, czas, c1_kolor(m->tekst, 255), 0);
    w = w > 64 ? w : 64;
    c1_tekst(o, C1_CZ_MALA, CZAS_P - c1_tekst_szer(C1_CZ_MALA, dni > 0 ? T("jutro") : dni < 0 ? T("wczoraj") : T("dziś")),
             KARTA_Y + 58, dni > 0 ? T("jutro") : dni < 0 ? T("wczoraj") : T("dziś"), c1_kolor(m->tekst3, 255), 0);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TEKST_X, KARTA_Y + 30, c1_t(c1_miasta[miasto].nazwa), c1_kolor(m->tekst, 255),
             CZAS_P - w - 16 - TEKST_X);
    c1_strefa_utc_tekst(odstep, utc_t, sizeof utc_t);
    roznica_tekst(roz, sizeof roz, odstep - odstep_lok);
    snprintf(linia, sizeof linia, "%s · %s", utc_t, roz);
    c1_tekst(o, C1_CZ_MALA, TEKST_X, KARTA_Y + 52, linia, c1_kolor(m->tekst3, 255), CZAS_P - w - 16 - TEKST_X);
    c1_el(C1_EL_ZMIENNE, "drugi zegar", TEKST_X, KARTA_Y, CZAS_P - TEKST_X, KARTA_H, 0); /* the time moves on */
}

/* The next (krok 1) or the previous (-1) city, round the list; saved ZAPIS_S later. */
static void zmien(int krok)
{
    miasto = (miasto + krok + c1_miasta_n) % c1_miasta_n;
    zmiana = c1_teraz();
}

int drugi_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int p = rodzaj == C1_WSK_WYJSCIE ? -1 : c1_przycisk_pod(strzalki, 2, x, y), zmienione = p != najechana;
    najechana = p;
    if (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY && p >= 0) {
        zmien(p == 0 ? -1 : 1);
        zmienione = 1;
    }
    return zmienione;
}

int drugi_klawisz(unsigned kod, int wartosc)
{
    if (wartosc == 0 || (kod != KEY_LEFT && kod != KEY_RIGHT))
        return 0;
    zmien(kod == KEY_LEFT ? -1 : 1);
    return 1;
}

int drugi_przewin(int32_t x, int32_t y, int32_t dy)
{
    int n;
    if (x < KARTA_X || x >= KARTA_X + KARTA_W || y < KARTA_Y || y >= KARTA_Y + KARTA_H)
        return 0;
    if ((n = c1_przewin_wiersze(&reszta_kolka, dy)) == 0)
        return 0;
    zmien(n > 0 ? 1 : -1);
    return 1;
}

void drugi_zapisz(void)
{
    const char *k = c1_miasta[miasto].klucz;
    if (zmiana <= 0)
        return;
    zmiana = 0;
    if (c1_skarb_zapisz(FD_SKARBIEC, C1_OB_MIASTO, k, strlen(k)) != 0) {
        if (!bez_zapisu++)
            c1_log(TAG, "drugi zegar: bez zapisu (brak skarbca)");
        return;
    }
    c1_log(TAG, "drugi zegar: %s (zapisano)", k);
}

int drugi_zegar(void)
{
    double zostalo = zmiana > 0 ? ZAPIS_S - (c1_teraz() - zmiana) : -1;
    if (zmiana > 0 && zostalo <= 0) {
        drugi_zapisz();
        return -1;
    }
    return zmiana > 0 ? (int)(zostalo * 1000) + 1 : -1;
}

void drugi_skarb(void)
{
    struct c1_komunikat k;
    int r;
    while ((r = c1_skarb_wynik(FD_SKARBIEC, &k)) > 0)
        ; /* a result of a save: a failed one is in skarbiec's log */
    if (r < 0)
        apl.kanaly[0].fd = -1; /* skarbiec went: no more saves (the window goes on) */
}
