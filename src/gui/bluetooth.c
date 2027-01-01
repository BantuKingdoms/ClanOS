/* C1 gui — Bluetooth on the top bar (0.31.5, ADR 0127; the owner's wish: a pill as the network's and the battery's): the rune in
 * the bar's pill — only on a computer with an adapter — and its popover "Bluetooth": the switch of the radio, the paired
 * devices (a click connects one or disconnects it, its battery) and the button "Ustawienia Bluetooth", where a new device is
 * paired. The service lets gui only this much: it cannot pair or forget (C1_BT_KLIENCI). The channel comes from nadzorca on
 * fd 5 (BT_KANAL); the state and the list — przybornik c1_bt_klient, shared with Ustawienia. Names never go to a log. */
#include <stdio.h>

#include "gui.h"
#include "c1_bt_klient.h"
#include "c1_jezyk.h"
#include "c1_log.h"

static struct c1_btk bt = C1_BTK_START(TAG);
static int otwarte, najechane = -1; /* the popover is open; C_* under the pointer */
static int32_t wys_teraz;           /* the open popover's height */

enum { C_PRZELACZNIK = 0, C_USTAWIENIA = 1, C_WIERSZ = 2 }; /* C_WIERSZ + the row */

#define P 16
#define PRZ_H 36
#define WIERSZ 40
#define WIERSZE_MAKS 5
#define LISTA_Y 92
#define SZER BLUETOOTH_OKIENKO_SZER

int bluetooth_fd(void)
{
    return bt.fd;
}

/* The rows of the popover: the places on the list of the paired devices, the connected ones first. */
static int wiersze(int w[WIERSZE_MAKS])
{
    int n = 0;
    for (int polaczone = 1; polaczone >= 0; polaczone--)
        for (int i = 0; i < bt.l.n && n < WIERSZE_MAKS; i++)
            if ((bt.l.u[i].bity & C1_BT_U_SPAROWANE) && !(bt.l.u[i].bity & C1_BT_U_POLACZONE) == !polaczone)
                w[n++] = i;
    return bt.l.stan == C1_BT_WLACZONY ? n : 0;
}

/* The height of what stands between the two lines; 0: nothing (the radio is off). */
static int32_t srodek_wys(void)
{
    int w[WIERSZE_MAKS], n = wiersze(w);
    return n > 0 ? n * WIERSZ + 8 : bt.l.stan == C1_BT_WLACZONY ? 44 : 0;
}

int32_t bluetooth_okienko_wys(void)
{
    return LISTA_Y - 8 + srodek_wys() + 9 + PRZ_H + 8;
}

int32_t bluetooth_szer(void)
{
    return c1_btk_jest(&bt) ? SIEC_KOMORKA : 0;
}

static int pracuje(void)
{
    int p = bt.l.stan == C1_BT_WLACZANIE;
    for (int i = 0; i < bt.l.n; i++)
        p |= (bt.l.u[i].bity & C1_BT_U_PRACUJE) != 0;
    return p;
}

static void zmiana(int co)
{
    int32_t wys = bluetooth_okienko_wys();
    if (co == 0)
        return;
    gora.brudna = 1;
    if (!otwarte)
        return;
    okienko_paska.brudna = 1;
    if (wys != wys_teraz)
        okienko_paska_wysokosc();
    wys_teraz = wys;
}

void bluetooth_kanal_nowy(int fd)
{
    c1_btk_kanal(&bt, fd);
    zmiana(C1_BTK_LISTA);
}

void bluetooth_odbierz(void)
{
    zmiana(c1_btk_odbierz(&bt));
}

/* The rune, 16 px: something is connected — cream; on — dimmed; connecting — with a terracotta dot; off — faint and crossed
 * out, as Wi-Fi's fan. */
void bluetooth_na_pasku(struct c1_obraz *o, int32_t x, uint32_t krem)
{
    static int zalogowany = -1, x_zalogowane;
    const float ix = (float)x + 8, y = 8;
    int wl = bt.l.stan == C1_BT_WLACZONY || bt.l.stan == C1_BT_WLACZANIE, praca = pracuje();
    int stan = bt.l.stan * 100 + bt.l.polaczone;
    c1_ikona(o, C1_IK_BLUETOOTH, ix, y, 16, !wl ? c1_kolor(C1_KREM, 70) : bt.l.polaczone > 0 ? krem : c1_kolor(C1_KREM, 130));
    if (!wl) {
        c1_kreska(o, ix + 2, y + 2, ix + 14, y + 14, 1.4f, c1_kolor(C1_KREM, 170));
    } else if (praca) {
        c1_kolo(o, ix + 13, y + 14, 2.6f, c1_kolor(C1_NOC, 255));
        c1_kolo(o, ix + 13, y + 14, 1.8f, c1_kolor(C1_TERAKOTA_JASNA, 255));
    }
    if (stan == zalogowany && x == x_zalogowane)
        return;
    c1_log(TAG, "bluetooth: %s, połączone %d (ikona w %d,8)", c1_bt_stan_nazwa(bt.l.stan), bt.l.polaczone, (int)ix);
    zalogowany = stan;
    x_zalogowane = x;
}

/* ---- the popover ---- */

static struct c1_przycisk przycisk(void)
{
    struct c1_przycisk p = { MARG + 8, MARG + LISTA_Y - 8 + srodek_wys() + 9, SZER - 16, PRZ_H, T("Ustawienia Bluetooth"),
                             C1_PRZ_CICHY };
    return p;
}

static int wlaczalny(void) /* the switch of the computer holds the radio, the adapter does not answer: nothing to switch */
{
    return bt.l.stan >= C1_BT_WYLACZONY && bt.l.stan <= C1_BT_WLACZONY;
}

static void wiersz(struct c1_obraz *o, const struct c1_motyw *m, int nr, const struct c1_btk_urz *u)
{
    int32_t x = MARG + 8, y = MARG + LISTA_Y - 4 + nr * WIERSZ, w = SZER - 16, prawa = x + w - 8, tw;
    int polaczone = (u->bity & C1_BT_U_POLACZONE) != 0, praca = (u->bity & C1_BT_U_PRACUJE) != 0;
    int hover = najechane == C_WIERSZ + nr;
    char t[64], el[24];
    if (hover)
        c1_zaokraglony(o, (float)x, (float)y, (float)w, WIERSZ - 4, 8, c1_kolor(m->najechanie, 255));
    if (praca)
        snprintf(t, sizeof t, T("Łączę…"));
    else if (hover)
        snprintf(t, sizeof t, "%s", polaczone ? T("Rozłącz") : T("Połącz"));
    else if (polaczone && u->bateria >= 0)
        snprintf(t, sizeof t, "%d%%", u->bateria);
    else
        snprintf(t, sizeof t, "%s", polaczone ? T("Połączono") : u->wynik ? T("Nie udało się") : "");
    tw = t[0] != '\0' ? c1_tekst_szer(C1_CZ_MALA, t) + 10 : 0;
    c1_ikona(o, c1_btk_ikona(u->rodzaj), (float)x + 8, (float)y + 9, 18, c1_kolor(polaczone ? m->tekst : m->tekst2, 255));
    c1_tekst(o, polaczone ? C1_CZ_MALA_MOCNA : C1_CZ_MALA, x + 36, y + 23, c1_btk_nazwa(u), c1_kolor(m->tekst, 255),
             w - 36 - 8 - tw - (polaczone ? 12 : 0));
    if (t[0] != '\0')
        c1_tekst(o, C1_CZ_MALA, prawa - (tw - 10), y + 23, t, c1_kolor(hover && !praca ? m->tekst : m->tekst2, 255), 0);
    if (polaczone && !praca) /* WYGLAD.md: connected — a sage dot */
        c1_kolo(o, (float)(prawa - tw + 1), (float)y + 18, 3.5f, c1_kolor(0x8a9a7bu, 255));
    snprintf(el, sizeof el, "Urządzenie %d", nr + 1); /* c1: opis ekranu — never its name */
    c1_el(C1_EL_PRZYCISK, el, x, y, w, WIERSZ - 4, polaczone ? C1_EL_WYBRANY : 0);
}

void bluetooth_okienko(struct c1_obraz *o, const struct c1_motyw *m)
{
    int w[WIERSZE_MAKS], n = wiersze(w), wl = bt.l.stan == C1_BT_WLACZONY || bt.l.stan == C1_BT_WLACZANIE;
    struct c1_przycisk p = przycisk();
    char stan[64];
    c1_tekst(o, C1_CZ_TYTUL, MARG + P, MARG + 44, "Bluetooth", c1_kolor(m->tekst, 255), 0); /* c1: bez tłumaczenia — nazwa techniki */
    c1_przelacznik(o, m, MARG + SZER - P - 36, MARG + 28, wl, !wlaczalny());
    /* c1: opis ekranu */
    c1_el(C1_EL_PRZYCISK, "Włącz Bluetooth", MARG + SZER - P - 42, MARG + 22, 48, 32,
          (wl ? C1_EL_WYBRANY : 0) | (wlaczalny() ? 0 : C1_EL_NIEDOSTEPNY));
    c1_btk_stan(&bt, stan, sizeof stan);
    c1_tekst(o, C1_CZ_MALA, MARG + P, MARG + 68, stan, c1_kolor(m->tekst2, 255), SZER - 2 * P);
    c1_prostokat(o, MARG + P, MARG + LISTA_Y - 8, SZER - 2 * P, 1, c1_kolor(m->tekst, 22));
    for (int i = 0; i < n; i++)
        wiersz(o, m, i, &bt.l.u[w[i]]);
    if (n == 0 && bt.l.stan == C1_BT_WLACZONY)
        c1_tekst(o, C1_CZ_MALA, MARG + P, MARG + LISTA_Y + 19, T("Brak sparowanych urządzeń"), c1_kolor(m->tekst2, 255), 0);
    if (srodek_wys() > 0)
        c1_prostokat(o, MARG + P, p.y - 8, SZER - 2 * P, 1, c1_kolor(m->tekst, 22));
    c1_przycisk(o, m, &p, C1_CZ_MALA_MOCNA, najechane == C_USTAWIENIA, 1);
}

void bluetooth_okienko_otwarte(int tak)
{
    int w[WIERSZE_MAKS];
    otwarte = tak;
    najechane = -1;
    wys_teraz = bluetooth_okienko_wys();
    if (tak)
        c1_log(TAG, "okienko bluetooth: %s, sparowane %d", c1_bt_stan_nazwa(bt.l.stan), wiersze(w));
}

/* What is under (x, y) of the popover's surface: C_*, or -1. */
static int pod(int32_t x, int32_t y)
{
    struct c1_przycisk p = przycisk();
    int w[WIERSZE_MAKS], n = wiersze(w), r = (y - (MARG + LISTA_Y - 4)) / WIERSZ;
    if (c1_przycisk_pod(&p, 1, x, y) == 0)
        return C_USTAWIENIA;
    if (wlaczalny() && x >= MARG + SZER - P - 42 && x < MARG + SZER - P + 6 && y >= MARG + 22 && y < MARG + 54)
        return C_PRZELACZNIK;
    return y >= MARG + LISTA_Y - 4 && r < n && x >= MARG + 8 && x < MARG + SZER - 8 ? C_WIERSZ + r : -1;
}

void bluetooth_okienko_wskaznik(const struct c1_komunikat *m)
{
    int c = m->c == C1_WSK_WYJSCIE ? -1 : pod(m->a, m->b), w[WIERSZE_MAKS], n = wiersze(w);
    if (c != najechane) {
        najechane = c;
        okienko_paska.brudna = 1;
    }
    if (c < 0 || m->c != C1_WSK_PUSZCZENIE || m->d != C1_PRZYCISK_LEWY)
        return;
    if (c == C_PRZELACZNIK) {
        c1_log(TAG, "okienko bluetooth: przełącznik");
        c1_btk_wlacz(&bt, bt.l.stan == C1_BT_WYLACZONY);
    } else if (c == C_USTAWIENIA) {
        c1_log(TAG, "okienko bluetooth: Ustawienia Bluetooth");
        do_nadzorcy(c1_komunikat_nowy(C1_KOM_POKAZ_USTAWIENIA, 0, C1_UST_MIEJSCE_BLUETOOTH, 0, 0, 0, 0));
        okienko_paska_zamknij();
    } else if (c - C_WIERSZ < n) {
        const struct c1_btk_urz *u = &bt.l.u[w[c - C_WIERSZ]];
        int rozlacz = (u->bity & (C1_BT_U_POLACZONE | C1_BT_U_PRACUJE)) != 0;
        c1_log(TAG, "okienko bluetooth: urządzenie %d — %s", c - C_WIERSZ + 1, rozlacz ? "rozłącz" : "połącz");
        c1_btk_dzialaj(&bt, &u->adr, rozlacz ? C1_BT_D_ROZLACZ : C1_BT_D_POLACZ);
    }
}
