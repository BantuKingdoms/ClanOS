/* C1 gui — the network on the top bar (0.9.0 step 7, 0.9.1): its state from nadzorca (fd 5, C1_KOM_SIEC_STAN; one way,
 * sender UID 0 checked by c1_odbierz_komunikat), its icon in the bar's pill and — 0.18.0 (the owner's wish: "a pill for
 * the Wi-Fi icon, as the battery and the sound have") — its popover "Sieć" under it, like the battery's: what kind of
 * connection, its state, the signal or how long it has been connected, and the button "Ustawienia sieci" (Ustawienia →
 * Sieć through nadzorca, C1_KOM_POKAZ_USTAWIENIA). Split from pasek_gorny.c before the popover (readability 7).
 * 0.20.7 (the owner's wish: the popover shows the network C1 is connected to): the name of the Wi-Fi network comes too
 * (C1_KOM_SIEC_NAZWA, two parts) — text from the air, cleaned by siec and checked whole here (c1_wifi_nazwa_dobra);
 * shown in the row "Sieć", never in a log (only its length). */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_liczba.h"
#include "c1_log.h"
#include "c1_wachlarz.h"
#include "c1_wifi.h"

static int siec = -1;                 /* C1_SIEC_* from nadzorca; -1: not known yet (no icon) */
static int kreski, kreski_zalogowane; /* 0.9.1 step 2: the bars of Wi-Fi when connected (SIEC_STAN e) */
static int32_t polaczono_od;          /* SIEC_STAN c: connected since (CLOCK_MONOTONIC s; 0: not connected) */
static int32_t siec_x_zalogowane;     /* the tests find the icon by the log line */
static int siec_zalogowana = -1, otwarte, hover_przycisk;
static uint8_t nazwa[C1_WIFI_NAZWA_MAKS], nazwa_czesc0[C1_WIFI_NAZWA_MAKS]; /* 0.20.7: SIEC_NAZWA; part 0 waits */
static int nazwa_dl, czesc0_jest;                                          /* bytes of `nazwa`, 0: none */

/* c1: napis do logu */
static const char *const stany[] = { "brak obsługiwanej karty", "kabel odłączony", "łączę (czekam na adres od routera)",
                                     "połączono", "Wi-Fi wyłączone", "Wi-Fi nie połączono", "Wi-Fi łączę",
                                     "Wi-Fi połączono" };

static int wifi(void)
{
    return siec >= C1_SIEC_WIFI_WYLACZONE && siec <= C1_SIEC_STAN_MAKS;
}

void siec_stan(const struct c1_komunikat *m)
{
    siec = m->a;
    kreski = m->e;
    polaczono_od = m->c;
    gora.brudna = 1;
    if (otwarte)
        okienko_paska.brudna = 1; /* the popover follows the state while it is open */
}

/* 0.20.7: SIEC_NAZWA part 0, then part 1: the whole name taken only when it is a name to show (or all zero: none). */
void siec_nazwa(const struct c1_komunikat *m)
{
    const int32_t p[5] = { m->a, m->b, m->c, m->d, m->e };
    uint8_t t[C1_WIFI_NAZWA_MAKS];
    int dl;
    if (m->obiekt == 0) {
        memset(nazwa_czesc0, 0, sizeof nazwa_czesc0);
        c1_wifi_nazwa_z_pol(p, 0, nazwa_czesc0);
        czesc0_jest = 1;
        return;
    }
    if (!czesc0_jest)
        return; /* part 1 without its part 0: nadzorca sends both again with the next change */
    czesc0_jest = 0;
    memcpy(t, nazwa_czesc0, sizeof t);
    c1_wifi_nazwa_z_pol(p, 1, t);
    for (dl = 0; dl < C1_WIFI_NAZWA_MAKS && t[dl] != 0; dl++)
        ;
    if (dl > 0 && !c1_wifi_nazwa_dobra(t, dl)) {
        c1_log(TAG, "sieć: nazwa sieci odrzucona (%d B)", dl);
        return;
    }
    memcpy(nazwa, t, sizeof nazwa);
    nazwa_dl = dl;
    if (otwarte)
        okienko_paska.brudna = 1;
}

/* The name is shown only with the state it belongs to. */
static int z_nazwa(void)
{
    return nazwa_dl > 0 && (siec == C1_SIEC_WIFI_LACZENIE || siec == C1_SIEC_WIFI_POLACZONO);
}

int32_t siec_szer(void)
{
    return siec >= C1_SIEC_BRAK_KARTY && siec <= C1_SIEC_STAN_MAKS ? SIEC_KOMORKA : 0;
}

/* The network icon (D1: sketch C, the plug), 16 px at x: connected — the plug with its cable; connecting — dimmed with
 * a terracotta dot; no cable — the plug alone, dimmed, with a small ×; no card — faint and crossed out. Without a cable
 * and with a Wi-Fi card (0.9.1, D1: sketch B): the fan — off: faint and crossed out; not connected: faint with a ×;
 * joining: faint with a terracotta dot; connected: the filled part is the signal (step 2). */
static void rysuj_siec(struct c1_obraz *o, float x, uint32_t krem)
{
    char opis[48];
    const float y = 8;
    const uint32_t slaby = c1_kolor(C1_KREM, 110), tlo = c1_kolor(C1_NOC, 255);
    switch (siec) {
    case C1_SIEC_POLACZONO:
        c1_ikona(o, C1_IK_SIEC, x, y, 16, krem);
        break;
    case C1_SIEC_LACZENIE:
        c1_ikona(o, C1_IK_SIEC, x, y, 16, slaby);
        c1_kolo(o, x + 13, y + 14, 2.6f, tlo);
        c1_kolo(o, x + 13, y + 14, 1.8f, c1_kolor(C1_TERAKOTA_JASNA, 255));
        break;
    case C1_SIEC_BEZ_KABLA:
        c1_ikona(o, C1_IK_SIEC_BEZ_KABLA, x, y, 16, slaby);
        c1_kolo(o, x + 13, y + 13, 4.2f, tlo);
        c1_kreska(o, x + 11, y + 11, x + 15, y + 15, 1.3f, krem);
        c1_kreska(o, x + 15, y + 11, x + 11, y + 15, 1.3f, krem);
        break;
    case C1_SIEC_WIFI_WYLACZONE: /* 0.9.1 (D1: sketch B "Wachlarz"): faint and crossed out */
        c1_wachlarz(o, x, y, 16, 0, C1_KREM, 46, 0);
        c1_kreska(o, x + 2, y + 2, x + 14, y + 14, 1.4f, c1_kolor(C1_KREM, 170));
        break;
    case C1_SIEC_WIFI_NIE_POLACZONO: /* faint, with a small × */
        c1_wachlarz(o, x, y, 16, 0, C1_KREM, 90, 0);
        c1_kolo(o, x + 13, y + 13, 4.2f, tlo);
        c1_kreska(o, x + 11, y + 11, x + 15, y + 15, 1.3f, krem);
        c1_kreska(o, x + 15, y + 11, x + 11, y + 15, 1.3f, krem);
        break;
    case C1_SIEC_WIFI_LACZENIE: /* 0.9.1 step 2: faint, with a terracotta dot */
        c1_wachlarz(o, x, y, 16, 0, C1_KREM, 90, 0);
        c1_kolo(o, x + 13, y + 14, 2.6f, tlo);
        c1_kolo(o, x + 13, y + 14, 1.8f, c1_kolor(C1_TERAKOTA_JASNA, 255));
        break;
    case C1_SIEC_WIFI_POLACZONO: /* the filled part is the signal: 1–4 bars */
        c1_wachlarz(o, x, y, 16, kreski >= 1 && kreski <= 4 ? kreski : 1, C1_KREM, 70, 255);
        break;
    default:
        c1_ikona(o, C1_IK_SIEC_BEZ_KABLA, x, y, 16, c1_kolor(C1_KREM, 70));
        c1_kreska(o, x + 2, y + 2, x + 14, y + 14, 1.4f, c1_kolor(C1_KREM, 160));
        break;
    }
    /* c1: napis do logu */
    snprintf(opis, sizeof opis, siec == C1_SIEC_WIFI_POLACZONO ? "%s, kreski %d" : "%s", stany[siec], kreski);
    if (siec != siec_zalogowana || (int32_t)x != siec_x_zalogowane ||
        (siec == C1_SIEC_WIFI_POLACZONO && kreski != kreski_zalogowane)) {
        c1_log(TAG, "sieć: %s (ikona w %d,%d)", opis, (int)x, (int)y);
        siec_zalogowana = siec;
        siec_x_zalogowane = (int32_t)x;
        kreski_zalogowane = kreski;
    }
}

void siec_na_pasku(struct c1_obraz *o, int32_t x, uint32_t krem)
{
    rysuj_siec(o, (float)x + 8, krem);
}

/* ---- the popover "Sieć" (0.18.0) — the battery's shape: a title with a symbol, a state, two rows, a button ---- */

#define P 16      /* inside the popover */
#define PRZ_Y 156 /* the button "Ustawienia sieci" */
#define PRZ_H 36

/* What it says: the title, the state under it, and the second row (its label and value). */
static void opis(const char **tytul, const char **stan, char *etykieta, size_t ne, char *wartosc, size_t nw)
{
    static const char *const krotkie[] = { TS("Brak obsługiwanej karty"), TS("Kabel odłączony"), TS("Czekam na adres od routera"),
                                           TS("Połączono"), TS("Wyłączone"), TS("Nie połączono"), TS("Łączę…"), TS("Połączono") };
    static const char *const sygnaly[] = { TS("słaby"), TS("średni"), TS("dobry"), TS("bardzo dobry") };
    struct timespec t;
    char c[32];
    *tytul = wifi() ? "Wi-Fi" : siec == C1_SIEC_BRAK_KARTY ? T("Sieć") : T("Sieć przewodowa");
    *stan = siec >= 0 && siec <= C1_SIEC_STAN_MAKS ? c1_t(krotkie[siec]) : "";
    if (siec == C1_SIEC_WIFI_POLACZONO) {
        snprintf(etykieta, ne, T("Sygnał"));
        snprintf(wartosc, nw, "%s", c1_t(sygnaly[(kreski >= 1 && kreski <= 4 ? kreski : 1) - 1]));
        return;
    }
    snprintf(etykieta, ne, T("Połączono od"));
    clock_gettime(CLOCK_MONOTONIC, &t);
    if (siec == C1_SIEC_POLACZONO && polaczono_od > 0 && (int64_t)t.tv_sec >= polaczono_od) {
        c1_minuty(c, sizeof c, (long)(((int64_t)t.tv_sec - polaczono_od) / 60));
        snprintf(wartosc, nw, "%s", c);
    } else {
        snprintf(wartosc, nw, T("brak"));
    }
}

static struct c1_przycisk przycisk(void)
{
    struct c1_przycisk p = { MARG + 8, MARG + PRZ_Y, SIEC_OKIENKO_SZER - 16, PRZ_H, T("Ustawienia sieci"), C1_PRZ_CICHY };
    return p;
}

static void zaloguj_okienko(void)
{
    const char *tytul, *stan;
    char e[32], w[32], n[32] = "";
    opis(&tytul, &stan, e, sizeof e, w, sizeof w);
    /* c1: napis do logu */
    if (z_nazwa())
        snprintf(n, sizeof n, ", nazwa sieci %d B", nazwa_dl); /* its length only: the name is text from the air */
    c1_log(TAG, "okienko sieci: %s, %s, %s %s%s", tytul, stan, e, w, n);
}

void siec_okienko_otwarte(int tak)
{
    otwarte = tak;
    hover_przycisk = 0;
    if (tak)
        zaloguj_okienko();
}

/* A row: its label at the left, its value at the right. */
static void wiersz(struct c1_obraz *o, const struct c1_motyw *m, int32_t y, const char *etykieta, const char *wartosc)
{
    int32_t prawa = MARG + SIEC_OKIENKO_SZER - P;
    c1_tekst(o, C1_CZ_MALA, MARG + P, y, etykieta, c1_kolor(m->tekst2, 255), 0);
    c1_tekst(o, C1_CZ_MALA_MOCNA, prawa - c1_tekst_szer(C1_CZ_MALA_MOCNA, wartosc), y, wartosc, c1_kolor(m->tekst, 255), 0);
}

/* 0.20.7: the row "Sieć" — the network's name at the right, cut with "…" (whole characters) to what fits after the
 * label. */
static void wiersz_nazwy(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    char t[C1_WIFI_NAZWA_MAKS + 4];
    int32_t prawa = MARG + SIEC_OKIENKO_SZER - P, maks = prawa - (MARG + P + c1_tekst_szer(C1_CZ_MALA, T("Sieć")) + 12);
    size_t dl = (size_t)nazwa_dl;
    memcpy(t, nazwa, dl);
    t[dl] = '\0';
    if (c1_tekst_szer(C1_CZ_MALA_MOCNA, t) > maks) {
        do {
            while (dl > 0 && ((unsigned char)nazwa[dl - 1] & 0xC0) == 0x80)
                dl--; /* back over the continuation bytes of the last character */
            if (dl > 0)
                dl--;
            memcpy(t, nazwa, dl);
            memcpy(t + dl, "\xE2\x80\xA6", 4); /* "…" and the end */
        } while (dl > 0 && c1_tekst_szer(C1_CZ_MALA_MOCNA, t) > maks);
    }
    wiersz(o, m, y, T("Sieć"), t);
}

/* The symbol, larger and in the colours of the theme (the bar's one is cream on the dark bar): the fan with its bars,
 * or the plug; faint when not connected. */
static void symbol(struct c1_obraz *o, const struct c1_motyw *m, float x, float y)
{
    if (wifi())
        c1_wachlarz(o, x, y, 28, siec == C1_SIEC_WIFI_POLACZONO ? (kreski >= 1 && kreski <= 4 ? kreski : 1) : 0, m->tekst,
                    siec == C1_SIEC_WIFI_POLACZONO ? 60 : 50, 255);
    else
        c1_ikona(o, siec == C1_SIEC_POLACZONO ? C1_IK_SIEC : C1_IK_SIEC_BEZ_KABLA, x, y, 28,
                 c1_kolor(m->tekst, siec == C1_SIEC_POLACZONO ? 255 : 110));
}

void siec_okienko(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *tytul, *stan;
    char e[32], w[32];
    struct c1_przycisk p = przycisk();
    opis(&tytul, &stan, e, sizeof e, w, sizeof w);
    c1_tekst(o, C1_CZ_TYTUL, MARG + P, MARG + 44, tytul, c1_kolor(m->tekst, 255), 0);
    symbol(o, m, MARG + SIEC_OKIENKO_SZER - P - 30, MARG + 22);
    c1_tekst(o, C1_CZ_MALA, MARG + P, MARG + 68, stan, c1_kolor(m->tekst2, 255), 0);
    c1_prostokat(o, MARG + P, MARG + 84, SIEC_OKIENKO_SZER - 2 * P, 1, c1_kolor(m->tekst, 22));
    if (z_nazwa()) /* 0.20.7: the network instead of "Połączenie: Wi-Fi" (the title says Wi-Fi) */
        wiersz_nazwy(o, m, MARG + 110);
    else
        wiersz(o, m, MARG + 110, T("Połączenie"), wifi() ? "Wi-Fi" : siec == C1_SIEC_BRAK_KARTY ? T("brak") : T("kabel"));
    wiersz(o, m, MARG + 134, e, w);
    c1_prostokat(o, MARG + P, MARG + 148, SIEC_OKIENKO_SZER - 2 * P, 1, c1_kolor(m->tekst, 22));
    c1_przycisk(o, m, &p, C1_CZ_MALA_MOCNA, hover_przycisk, 1);
    /* the title, the symbol, the state and the rows' values change by themselves (the rows' labels do not) */
    c1_el(C1_EL_ZMIENNE, "Stan sieci", MARG, MARG, SIEC_OKIENKO_SZER, 80, 0);
    c1_el(C1_EL_ZMIENNE, "Liczby sieci", MARG + P + 40, MARG + 92, SIEC_OKIENKO_SZER - 2 * P - 40, 50, 0);
}

/* The pointer over the popover (its surface's coordinates): the button opens Ustawienia on Sieć, the popover closes. */
void siec_okienko_wskaznik(const struct c1_komunikat *m)
{
    struct c1_przycisk p = przycisk();
    int nad = m->c != C1_WSK_WYJSCIE && c1_przycisk_pod(&p, 1, m->a, m->b) == 0;
    if (nad != hover_przycisk) {
        hover_przycisk = nad;
        okienko_paska.brudna = 1;
    }
    if (nad && m->c == C1_WSK_PUSZCZENIE && m->d == C1_PRZYCISK_LEWY) {
        c1_log(TAG, "okienko sieci: Ustawienia sieci");
        do_nadzorcy(c1_komunikat_nowy(C1_KOM_POKAZ_USTAWIENIA, 0, C1_UST_MIEJSCE_SIEC, 0, 0, 0, 0));
        okienko_paska_zamknij();
    }
}
