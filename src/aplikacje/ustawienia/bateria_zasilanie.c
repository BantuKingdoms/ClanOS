/* C1 Ustawienia — Bateria → Zasilanie (ADR 0096, #123): the power plan and whether the second graphics card may sleep,
 * each chosen from a dropdown list (c1_lista, as in Ekran), and what every graphics card does now — a sleeping one too.
 * nadzorca sends the state (ENERGIA_STAN, ZASOBY_KARTY, ZASOBY_KARTA_STAN) and does the work (energia.c); a choice goes
 * to it as ENERGIA_USTAW. A computer without a battery shows the same content as the section "Zasilanie" (bateria.c).
 * Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "../zasoby/modele.h"
#include "c1_energia.h"
#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_lista.h"
#include "c1_log.h"
#include "ustawienia.h"

#define POLE_W 340 /* "Automatyczny (zrównoważony)" with "zalecany" beside it */
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + C1_LISTA_POLE_H + 22)
#define PLAN_H 116 /* the plan: a caption, the list, two lines of hint and the gap */
#define DRUGA_H 98 /* the second card: one line of hint */
#define KARTA_H 40 /* a card: its name, what it does */

static struct c1_lista plan, druga;
static struct c1_komunikat stan; /* ENERGIA_STAN; typ 0: not yet */
static struct {
    int32_t producent, urzadzenie, rewizja;
    int stan, powod;
} karty[C1_ZASOBY_KARTY_MAKS];
static int ile_kart;

static const char *nazwa_planu(int p)
{
    return p == C1_PLAN_OSZCZEDNY    ? T("Oszczędzanie energii")
           : p == C1_PLAN_WYDAJNOSC ? T("Wysoka wydajność")
                                    : T("Zrównoważony");
}

void bateria_zasilanie_odbierz(const struct c1_komunikat *k)
{
    if (k->typ == C1_KOM_ENERGIA_STAN) {
        if (stan.typ == 0 || stan.a != k->a || stan.b != k->b || stan.c != k->c || stan.d != k->d || stan.e != k->e)
            c1_log(TAG, "zasilanie: plan %d, w mocy %d, usypianie drugiej karty %d, kart %d, możliwości %d", (int)k->a,
                   (int)k->b, (int)k->c, (int)k->d, (int)k->e);
        stan = *k;
    } else if (k->typ == C1_KOM_ZASOBY_KARTY) {
        karty[k->a].producent = k->b, karty[k->a].urzadzenie = k->c, karty[k->a].rewizja = k->d;
        ile_kart = k->e;
    } else {
        karty[k->a].stan = k->b, karty[k->a].powod = k->c;
    }
}

/* What the plan in force does on this computer, in two lines. */
static void opis_planu(char *a, size_t na, char *b, size_t nb)
{
    int fl = stan.e, proc = (fl & (C1_ENERGIA_FL_CPU | C1_ENERGIA_FL_TURBO)) != 0, p = stan.b;
    b[0] = '\0';
    if (!proc && !(fl & C1_ENERGIA_FL_PROFIL)) {
        snprintf(a, na, T("Ten komputer nie daje sterować procesorem ani wentylatorami."));
        snprintf(b, nb, T("Plan „Oszczędzanie energii” ogranicza okna sesji do 60 klatek na sekundę."));
    } else if (p == C1_PLAN_OSZCZEDNY) {
        snprintf(a, na, "%s%s.",
                 fl & C1_ENERGIA_FL_TURBO ? T("Procesor nie przyspiesza do pełnej prędkości")
                 : proc                   ? T("Procesor oszczędza prąd")
                                          : T("Laptop pracuje cicho"),
                 proc && (fl & C1_ENERGIA_FL_PROFIL) ? T(", laptop pracuje ciszej") : "");
        snprintf(b, nb, T("Okna sesji rysują najwyżej 60 klatek na sekundę."));
    } else if (p == C1_PLAN_WYDAJNOSC) {
        snprintf(a, na, T("Procesor jest zawsze gotowy na pełną prędkość."));
        snprintf(b, nb, T("Komputer jest cieplejszy i głośniejszy, a bateria starcza na krócej."));
    } else {
        snprintf(a, na, T("Procesor przyspiesza, gdy trzeba, i zwalnia, gdy nic się nie dzieje."));
    }
}

static void przygotuj_listy(int32_t y)
{
    char t[sizeof plan.p[0].tekst];
    if (plan.nazwa == NULL) {
        c1_lista_zacznij(&plan, T("Plan zasilania"), TRESC_X, 0, POLE_W);
        c1_lista_zacznij(&druga, T("Druga karta graficzna"), TRESC_X, 0, POLE_W);
    }
    plan.y = y + POLE_Y;
    druga.y = y + PLAN_H + POLE_Y;
    c1_lista_wiersze(&plan);
    if (stan.a == C1_PLAN_AUTO)
        snprintf(t, sizeof t, T("Automatyczny (%s)"), stan.b == C1_PLAN_OSZCZEDNY ? T("oszczędza") : T("zrównoważony"));
    else
        snprintf(t, sizeof t, T("Automatyczny"));
    snprintf(c1_lista_dodaj(&plan, t, C1_PLAN_AUTO)->dopisek, sizeof plan.p[0].dopisek, T("zalecany"));
    for (int p = C1_PLAN_OSZCZEDNY; p <= C1_PLAN_MAKS; p++)
        c1_lista_dodaj(&plan, nazwa_planu(p), p);
    c1_lista_wybierz(&plan, stan.a);
    c1_lista_wiersze(&druga);
    c1_lista_dodaj(&druga, T("Śpi, gdy nie jest potrzebna"), C1_GPU_SEN_AUTO);
    c1_lista_dodaj(&druga, T("Zawsze gotowa"), C1_GPU_SEN_AKTYWNA);
    c1_lista_wybierz(&druga, stan.c);
}

static void rysuj_karty(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    int32_t szer = apl.szer - TRESC_X - 24;
    int n = ile_kart;
    char nazwa[96];
    c1_tekst(o, C1_CZ_MALA, TRESC_X, y + PODPIS_Y, n > 1 ? T("Karty graficzne") : T("Karta graficzna"), c1_kolor(m->tekst2, 255), 0);
    zmienne("Karty graficzne teraz", y + PODPIS_Y + 6, (n + 1) * KARTA_H);
    y += PODPIS_Y + 24;
    for (int i = 0; i < n; i++, y += KARTA_H) {
        if (!model_karty(nazwa, sizeof nazwa, (uint16_t)karty[i].producent, (uint16_t)karty[i].urzadzenie,
                         (uint8_t)karty[i].rewizja))
            snprintf(nazwa, sizeof nazwa, T("Karta graficzna"));
        c1_tekst(o, C1_CZ_TEKST, TRESC_X, y, nazwa, c1_kolor(m->tekst, 255), szer);
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + 18, karta_opis_stanu(karty[i].stan, karty[i].powod), c1_kolor(m->tekst2, 255), szer);
    }
    if (stan.e & C1_ENERGIA_FL_ECO) {
        c1_tekst(o, C1_CZ_TEKST, TRESC_X, y, T("Druga karta graficzna"), c1_kolor(m->tekst, 255), szer);
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + 18, T("Odłączona: Windows włączył tryb „Eco” laptopa i tylko on może go wyłączyć"),
                 c1_kolor(m->tekst2, 255), szer);
    }
}

void bateria_zasilanie_rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    char a[128], b[128];
    if (stan.typ == 0) {
        c1_tekst(o, C1_CZ_TEKST, TRESC_X, y + 16, T("Czekam na dane…"), c1_kolor(m->tekst2, 255), 0);
        return;
    }
    przygotuj_listy(y);
    opis_planu(a, sizeof a, b, sizeof b);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, y + PODPIS_Y, T("Plan zasilania"), c1_kolor(m->tekst2, 255), 0);
    c1_lista_pole(o, m, &plan);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, a, c1_kolor(m->tekst3, 255), 0);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y + 18, b, c1_kolor(m->tekst3, 255), 0);
    y += PLAN_H;
    if (stan.d >= 2) {
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + PODPIS_Y, T("Druga karta graficzna"), c1_kolor(m->tekst2, 255), 0);
        c1_lista_pole(o, m, &druga);
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, T("Śpiąca karta prawie nie bierze prądu i budzi się sama."),
                 c1_kolor(m->tekst3, 255), 0);
        y += DRUGA_H;
    }
    rysuj_karty(o, m, y);
    c1_lista_panel(o, m, &plan, apl.wys);
    if (stan.d >= 2)
        c1_lista_panel(o, m, &druga, apl.wys);
}

int bateria_zasilanie_otwarta(void)
{
    return plan.otwarta || druga.otwarta;
}

int bateria_zasilanie_najechanie(int32_t x, int32_t y)
{
    int r;
    if (stan.typ == 0 || plan.nazwa == NULL)
        return 0;
    r = c1_lista_najechanie(&plan, x, y, apl.wys) != C1_LW_NIC;
    return (stan.d >= 2 && c1_lista_najechanie(&druga, x, y, apl.wys) != C1_LW_NIC) || r;
}

/* A click for list `l`, whose choice changes `co` (C1_ENERGIA_CO_*); 1 = taken. */
static int klik_listy(struct c1_lista *l, int co, int32_t teraz, int32_t x, int32_t y)
{
    int nowa = 0;
    enum c1_lista_wynik w = c1_lista_klik(l, x, y, apl.wys, &nowa);
    if (w == C1_LW_NIC)
        return 0;
    if (w == C1_LW_WYBRANA && nowa != teraz) { /* the field changes when nadzorca answers with a new state */
        struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_ENERGIA_USTAW, 0, co, nowa, 0, 0, 0);
        if (c1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) == 0)
            c1_log(TAG, "zasilanie: %s → %d", l->nazwa, nowa);
    }
    c1_apl_odswiez(&apl);
    return 1;
}

int bateria_zasilanie_klik(int32_t x, int32_t y)
{
    if (stan.typ == 0 || plan.nazwa == NULL)
        return 0;
    if (druga.otwarta)
        return klik_listy(&druga, C1_ENERGIA_CO_GPU, stan.c, x, y);
    return klik_listy(&plan, C1_ENERGIA_CO_PLAN, stan.a, x, y) ||
           (stan.d >= 2 && klik_listy(&druga, C1_ENERGIA_CO_GPU, stan.c, x, y));
}

int bateria_zasilanie_przewin(int32_t x, int32_t y, int wiersze)
{
    struct c1_lista *l = plan.otwarta ? &plan : &druga;
    return l->otwarta && c1_lista_przewin(l, x, y, wiersze, apl.wys) != C1_LW_NIC;
}

int bateria_zasilanie_zamknij(void)
{
    int a = c1_lista_zamknij(&plan) != C1_LW_NIC, b = c1_lista_zamknij(&druga) != C1_LW_NIC;
    return a || b;
}
