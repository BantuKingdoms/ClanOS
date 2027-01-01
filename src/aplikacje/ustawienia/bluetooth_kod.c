/* C1 Ustawienia — Bluetooth: the question of a pairing, over the section (0.31.5, ADR 0127): "the same number on both?" (a device
 * with a screen) or "type this number on the keyboard and press Enter" (a keyboard: how many digits are in). The number comes
 * from the adapter; it is what proves that nobody stands between C1 and the device, so "Tak" is only a click — never a key,
 * which another keyboard could send. The number never goes to a log. Part of Ustawienia. */
#include <stdio.h>

#include "c1_bt_klient.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_menu.h"
#include "ustawienia.h"

#define OKNO_W 380
#define OKNO_H 212
#define PRZ_H 34
#define CYFRY 6

static int najechany = -1;

static int jest(void)
{
    return bt.pytanie.nr != 0;
}

static void ramka(int32_t *x, int32_t *y)
{
    *x = BOK + (apl.szer - BOK - OKNO_W) / 2;
    *y = C1_OKNO_TYTUL + (apl.wys - C1_OKNO_TYTUL - OKNO_H) / 2;
}

/* "Tak" and "Nie", or "Przerwij" alone; how many. */
static int przyciski(struct c1_przycisk p[2])
{
    int porownaj = bt.pytanie.co == C1_BT_P_POROWNAJ;
    int32_t x, y, prawa;
    ramka(&x, &y);
    prawa = x + OKNO_W - 20;
    p[0] = (struct c1_przycisk){ .etykieta = porownaj ? T("Tak, sparuj") : T("Przerwij"), .styl = porownaj ? C1_PRZ_GLOWNY : C1_PRZ_ZWYKLY };
    p[1] = (struct c1_przycisk){ .etykieta = T("Nie"), .styl = C1_PRZ_ZWYKLY };
    for (int i = 0; i < 1 + porownaj; i++) {
        p[i].w = c1_tekst_szer(C1_CZ_TEKST_MOCNA, p[i].etykieta) + 32;
        p[i].h = PRZ_H;
        p[i].x = prawa - p[i].w;
        p[i].y = y + OKNO_H - 52;
        prawa = p[i].x - 10;
    }
    return 1 + porownaj;
}

struct akapit {
    struct c1_obraz *o;
    int32_t x, y;
    uint32_t kolor;
};

static void linia(const char *t, int nr, void *kontekst)
{
    const struct akapit *a = kontekst;
    c1_tekst(a->o, C1_CZ_MALA, a->x, a->y + nr * 18, t, a->kolor, 0);
}

/* The number, its digits apart; those already typed in the accent. */
static void kod(struct c1_obraz *o, const struct c1_motyw *m, int32_t srodek, int32_t y)
{
    char t[16], c[2] = "";
    snprintf(t, sizeof t, "%06d", bt.pytanie.kod);
    for (int i = 0; i < CYFRY; i++) {
        int32_t x = srodek + (2 * i - CYFRY + 1) * 13 + (i >= CYFRY / 2 ? 6 : -6);
        int wpisana = bt.pytanie.co == C1_BT_P_WPISZ && i < bt.pytanie.wpisane;
        c[0] = t[i];
        c1_tekst(o, C1_CZ_TYTUL, x - c1_tekst_szer(C1_CZ_TYTUL, c) / 2, y, c, c1_kolor(wpisana ? m->akcent : m->tekst, 255), 0);
        if (bt.pytanie.co == C1_BT_P_WPISZ)
            c1_prostokat(o, x - 8, y + 8, 16, 2, c1_kolor(wpisana ? m->akcent : m->linia, 255));
    }
}

void bluetooth_kod_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    const struct c1_btk_urz *u;
    int porownaj = bt.pytanie.co == C1_BT_P_POROWNAJ, n;
    int32_t x, y;
    struct c1_przycisk p[2];
    struct akapit a;
    if (!jest())
        return;
    ramka(&x, &y);
    n = przyciski(p);
    u = c1_btk_znajdz(&bt, &bt.pytanie.adr);
    c1_zaokraglony(o, 1, C1_OKNO_TYTUL, (float)apl.szer - 2, (float)(apl.wys - C1_OKNO_TYTUL) - 1, 0, c1_kolor(0x000000, 64));
    c1_cien(o, (float)x, (float)y, OKNO_W, OKNO_H, 12, 4, 16, 60);
    c1_zaokraglony(o, (float)x, (float)y, OKNO_W, OKNO_H, 12, c1_kolor(m->pole, 255));
    c1_obrys(o, (float)x, (float)y, OKNO_W, OKNO_H, 12, 1, c1_kolor(m->linia, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + 20, y + 34, u != NULL ? c1_btk_nazwa(u) : T("Nowe urządzenie"), c1_kolor(m->tekst, 255), OKNO_W - 40);
    a = (struct akapit){ o, x + 20, y + 60, c1_kolor(m->tekst2, 255) };
    c1_zawin(porownaj ? T("Czy urządzenie pokazuje ten sam numer?") : T("Wpisz ten numer na tej klawiaturze i naciśnij na niej Enter."),
             OKNO_W - 40, C1_CZ_MALA, linia, &a);
    kod(o, m, x + OKNO_W / 2, y + 114);
    for (int i = 0; i < n; i++) {
        c1_przycisk(o, m, &p[i], C1_CZ_TEKST_MOCNA, najechany == i, 1);
        /* c1: opis ekranu */
        c1_el(C1_EL_PRZYCISK, i == 1 ? "Nie paruj" : porownaj ? "Tak, sparuj" : "Przerwij parowanie", p[i].x, p[i].y, p[i].w, p[i].h, 0);
    }
}

void bluetooth_kod_nowe(void)
{
    static uint32_t zalogowane;
    if (bt.pytanie.nr != zalogowane && jest())
        c1_log(TAG, "bluetooth: pytanie parowania: %s", bt.pytanie.co == C1_BT_P_POROWNAJ ? "porównaj numery" : "wpisz numer");
    zalogowane = bt.pytanie.nr;
}

int bluetooth_kod_otwarte(void)
{
    return sekcja == S_BLUETOOTH && jest();
}

int bluetooth_kod_najechanie(int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    int nowy = x < 0 ? -1 : c1_przycisk_pod(p, przyciski(p), x, y);
    if (nowy == najechany)
        return 0;
    najechany = nowy;
    return 1;
}

static void odpowiedz(int tak)
{
    struct c1_bt_adres a = bt.pytanie.adr;
    c1_log(TAG, "bluetooth: odpowiedź: %s", tak ? "tak" : "nie");
    if (bt.pytanie.co == C1_BT_P_POROWNAJ)
        c1_btk_odpowiedz(&bt, tak);
    else
        c1_btk_dzialaj(&bt, &a, C1_BT_D_PRZERWIJ);
    bt.pytanie.nr = 0;
    najechany = -1;
    c1_apl_odswiez(&apl);
}

int bluetooth_kod_klik(int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    int c = c1_przycisk_pod(p, przyciski(p), x, y);
    if (c >= 0)
        odpowiedz(c == 0 && bt.pytanie.co == C1_BT_P_POROWNAJ);
    return c >= 0;
}

/* Esc, or another section: no. */
int bluetooth_kod_zamknij(void)
{
    if (!jest())
        return 0;
    odpowiedz(0);
    return 1;
}
