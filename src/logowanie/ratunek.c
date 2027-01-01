/* C1 logowanie — the rescue screen (0.13.0 step 3, ADR 0058; the owner's D2: the previous version and the report).
 *
 * The program of the password screen started by nadzorca with "--ratunek" when GRUB started C1 in the rescue mode: the
 * same full-screen panel (role LOGOWANIE: ekran gives it every key), no skarbiec. A dark screen with the C1 mark, "Tryb
 * ratunkowy", the version, and four buttons in a column — "Uruchom C1 normalnie", "Uruchom poprzednią wersję (X)" (only when
 * the other slot holds a system), "Zapisz raport na pendrive", "Wyłącz komputer" — under them what the report did. Keys:
 * up/down (Tab) choose, Enter presses; the mouse too.
 * fd 4: requests to nadzorca (OCHRONA NORMALNIE / POPRZEDNIA / RAPORT, WYLACZ), fd 5: its state (OCHRONA RATUNEK). */
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_klient.h"
#include "c1_log.h"
#include "c1_manifest.h"
#include "c1_odbior.h"
#include "c1_okno.h"
#include "c1_raport_opis.h"
#include "c1_wydania.h"
#include "logowanie.h"

#define SZER 460
#define PRZ_H 44
#define ODSTEP 12

enum { P_NORMALNIE, P_POPRZEDNIA, P_RAPORT, P_WYLACZ, P_LICZBA };
static struct c1_klient k;
static struct c1_powierzchnia ekr;
static struct c1_komunikat stan; /* OCHRONA RATUNEK (typ 0: not yet) */
static int wybrany, hover = -1, bat = 1, zalogowane;
static char poprzednia[64];

static int widoczny(int i)
{
    return i != P_POPRZEDNIA || (stan.typ == C1_KOM_OCHRONA && stan.c > 0);
}

static int32_t gora(void)
{
    return k.wys_ekranu / 2 - 40;
}

/* The visible buttons, in order; their number. */
static int przyciski(struct c1_przycisk p[P_LICZBA], int nr[P_LICZBA])
{
    static const char *const e[P_LICZBA] = { TS("Uruchom C1 normalnie"), NULL, TS("Zapisz raport na pendrive"), TS("Wyłącz komputer") };
    char w[16];
    int i, n = 0;
    c1_wersja_tekst(stan.typ == C1_KOM_OCHRONA ? (uint32_t)stan.c : 0, w, sizeof w);
    snprintf(poprzednia, sizeof poprzednia, T("Uruchom poprzednią wersję (%s)"), w);
    for (i = 0; i < P_LICZBA; i++) {
        if (!widoczny(i))
            continue;
        p[n].etykieta = i == P_POPRZEDNIA ? poprzednia : c1_t(e[i]);
        p[n].x = k.szer_ekranu / 2 - SZER / 2;
        p[n].y = gora() + n * (PRZ_H + ODSTEP);
        p[n].w = SZER;
        p[n].h = PRZ_H;
        p[n].styl = i == P_NORMALNIE ? C1_PRZ_GLOWNY : C1_PRZ_ZWYKLY;
        nr[n++] = i;
    }
    return n;
}

static const char *o_raporcie(char *b, size_t n)
{
    const char *t = stan.typ == C1_KOM_OCHRONA ? c1_raport_opis(stan.d, stan.e, b, n) : "";
    return t ? t : T("Raport pomoże znaleźć przyczynę: zabierz go do innego komputera.");
}

static void rysuj(void)
{
    struct c1_obraz *o = c1_pow_rysuj(&ekr);
    const struct c1_motyw *m = c1_motyw(1);
    struct c1_przycisk p[P_LICZBA];
    int nr[P_LICZBA], n, i;
    int32_t cx = k.szer_ekranu / 2, x = cx - SZER / 2, y0 = gora();
    char w[16], t[128];
    if (o == NULL)
        return;
    c1_wyczysc(o, c1_kolor(C1_NOC, 255));
    c1_rysuj_znak(o, 40, 38, 22);
    c1_tekst(o, C1_CZ_MALA_MOCNA, 60, 43, "Clan C1", c1_kolor(C1_KREM, 230), 0);
    c1_tekst(o, C1_CZ_TYTUL, x, y0 - 118, T("Tryb ratunkowy"), c1_kolor(C1_KREM, 255), 0);
    c1_wersja_tekst(stan.typ == C1_KOM_OCHRONA ? (uint32_t)stan.b : 0, w, sizeof w);
    snprintf(t, sizeof t, T("C1 %s%s uruchomił się bez pulpitu, żeby pomóc Ci go naprawić."), stan.b > 0 ? w : C1_WERSJA,
             C1_WERSJA_BETA_DOP);
    c1_tekst(o, C1_CZ_TEKST, x, y0 - 78, t, c1_kolor(C1_KREM, 230), SZER);
    c1_tekst(o, C1_CZ_MALA, x, y0 - 50, T("Twoje dane są bezpieczne: ten tryb ich nie otwiera."), c1_kolor(C1_KREM, 170), SZER);
    n = przyciski(p, nr);
    for (i = 0; i < n; i++) {
        c1_przycisk(o, m, &p[i], C1_CZ_TEKST_MOCNA, hover == i || wybrany == nr[i], 1);
        if (wybrany == nr[i]) /* the keyboard's choice: a ring around it */
            c1_obrys(o, (float)p[i].x - 4, (float)p[i].y - 4, (float)p[i].w + 8, (float)p[i].h + 8, 14, 2.0f,
                     c1_kolor(C1_TERAKOTA, 255));
    }
    c1_tekst(o, C1_CZ_MALA, x, y0 + n * (PRZ_H + ODSTEP) + 16, o_raporcie(t, sizeof t),
             c1_kolor(stan.d == C1_RAP_BLAD || stan.d == C1_RAP_BRAK_PENDRIVE ? C1_TERAKOTA : C1_KREM, 200), SZER);
    c1_tekst(o, C1_CZ_MALA, x, k.wys_ekranu - 40, T("Strzałki wybierają, Enter zatwierdza."), c1_kolor(C1_KREM, 120), SZER);
    c1_pow_zatwierdz(&k, &ekr);
}

/* The tests click by this line (again after every change of the buttons). */
static void loguj(void)
{
    struct c1_przycisk p[P_LICZBA];
    int nr[P_LICZBA], n = przyciski(p, nr), i;
    char t[256];
    size_t d = 0;
    for (i = 0; i < n; i++)
        d += (size_t)snprintf(t + d, sizeof t - d, "%s%s %d,%d", i ? "; " : "", p[i].etykieta, p[i].x + p[i].w / 2,
                              p[i].y + p[i].h / 2);
    c1_log(TAG, "ekran ratunkowy: %s", t);
    zalogowane = n;
}

static void nacisnij(int i)
{
    struct c1_komunikat w = c1_komunikat_nowy(C1_KOM_OCHRONA, 0, 0, 0, 0, 0, 0);
    static const char *const nazwy[P_LICZBA] = { "uruchom normalnie", "poprzednia wersja", "zapisz raport", "wyłącz" }; /* c1: napis do logu */
    if (i < 0 || i >= P_LICZBA || !widoczny(i))
        return;
    c1_log(TAG, "ekran ratunkowy: %s", nazwy[i]);
    if (i == P_WYLACZ)
        w = c1_komunikat_nowy(C1_KOM_WYLACZ, 0, 0, 0, 0, 0, 0);
    else
        w.a = i == P_NORMALNIE ? C1_OCHR_NORMALNIE : i == P_POPRZEDNIA ? C1_OCHR_POPRZEDNIA : C1_OCHR_RAPORT;
    c1_kanal_wyslij(FD_NADZORCA, &w, sizeof w, -1);
}

static void klawisz(unsigned kod, int wartosc)
{
    int krok = kod == KEY_UP ? -1 : kod == KEY_DOWN || kod == KEY_TAB ? 1 : 0, i;
    if (wartosc == 0)
        return;
    if (kod == KEY_ENTER || kod == KEY_KPENTER) {
        nacisnij(wybrany);
        return;
    }
    for (i = 0; krok != 0 && i < P_LICZBA; i++) {
        wybrany = (wybrany + krok + P_LICZBA) % P_LICZBA;
        if (widoczny(wybrany))
            break;
    }
    ekr.brudna = 1;
}

static void wskaznik(const struct c1_komunikat *m)
{
    struct c1_przycisk p[P_LICZBA];
    int nr[P_LICZBA], n = przyciski(p, nr), w = c1_przycisk_pod(p, n, m->a, m->b);
    if (w != hover) {
        hover = w;
        ekr.brudna = 1;
    }
    if (m->c == C1_WSK_PUSZCZENIE && m->d == C1_PRZYCISK_LEWY && w >= 0)
        nacisnij(nr[w]);
}

static void od_nadzorcy(void)
{
    for (int i = 0; i < 16 && bat; i++) {
        struct c1_komunikat m;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(FD_BATERIA, 0, C1_KIER_OD_NADZORCY, &m, NULL);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC) {
            bat = 0;
            return;
        }
        if (w != C1_ODB_JEST || m.typ != C1_KOM_OCHRONA || m.a != C1_OCHR_RATUNEK)
            continue; /* the battery: not shown here */
        stan = m;
        ekr.brudna = 1;
        loguj();
        if (m.d == C1_RAP_ZAPISANY || m.d == C1_RAP_BLAD || m.d == C1_RAP_BRAK_PENDRIVE)
            c1_log(TAG, "ekran ratunkowy: raport %s", m.d == C1_RAP_ZAPISANY ? "zapisany" : "niezapisany");
    }
}

int ratunek_main(void)
{
    struct c1_komunikat m;
    struct c1_powierzchnia *p[] = { &ekr };
    c1_klient_start(&k, TAG);
    c1_pow_utworz(&k, &ekr, 1, k.szer_ekranu, k.wys_ekranu, C1_POW_PANEL, 0, 0);
    rysuj();
    loguj();
    for (;;) {
        struct pollfd f[2] = { { k.fd, POLLIN, 0 }, { bat ? FD_BATERIA : -1, POLLIN, 0 } };
        if (poll(f, 2, 1000) < 0 && errno != EINTR)
            c1_koniec(TAG, "poll: %s", strerror(errno));
        if (f[1].revents)
            od_nadzorcy();
        while (c1_odbierz(&k, p, 1, &m)) {
            if (m.typ == C1_KOM_KLAWISZ)
                klawisz((unsigned)m.a, m.b);
            else if (m.typ == C1_KOM_WSKAZNIK)
                wskaznik(&m);
            else if (m.typ == C1_KOM_WITAJ && k.nowy_rozmiar) {
                k.nowy_rozmiar = k.nowa_skala = 0; /* a new mode or scale (0.21.0): the panel again */
                c1_pow_usun(&k, &ekr);
                c1_pow_utworz(&k, &ekr, 1, k.szer_ekranu, k.wys_ekranu, C1_POW_PANEL, 0, 0);
                ekr.brudna = 1;
                loguj();
            }
        }
        if (ekr.brudna)
            rysuj();
    }
}
