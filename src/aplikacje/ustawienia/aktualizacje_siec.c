/* C1 Ustawienia — Aktualizacje through the network (0.10.5 step 2b, ADR 0046; the owner's D1 sketch A, D4, D5, D7, D13):
 * on a disk with C1 — "Sprawdzono dziś o 14:05 — masz najnowszą wersję", "Pobieram C1 0.10.6… 45 %", "C1 0.10.6 jest
 * gotowa" with what it changes (the announcement, c1_ogl_wybierz) and "Zainstaluj i uruchom ponownie", "Sprawdź teraz",
 * the switch "Sprawdzaj sam", "Wróć do poprzedniej wersji" (asked once more before it is sent); on a stick — "nagraj
 * nowy pendrive" (D5); 0.13.0 (ADR 0056): "C1 0.13.1 jest pobrana. Za kilka minut będzie gotowa." while a downloaded
 * version waits out its 20 minutes (D1: A), "Nie mogę sprawdzić, czy masz najnowszą wersję." for an announcement older
 * than 7 days (T1). From nadzorca on fd 7: AKT_STAN, AKT_ETAP, AKT_OPIS (a sealed memfd, read again with
 * c1_ogloszenie_czytaj: fail closed). To it: AKT_PROSBA. Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "c1_czas.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_manifest.h"
#include "c1_memfd.h"
#include "c1_ogloszenie.h"
#include "c1_wydania.h"
#include "ustawienia.h"

#define PRZ_H 36
#define WIERSZ 18

static struct c1_komunikat st, et; /* AKT_STAN, AKT_ETAP (typ 0: none yet) */
static struct c1_ogloszenie ogl;
static int ogl_jest, pytanie_wroc, hover = -1, zalogowany = -1;
enum { P_GLOWNY, P_SAM, P_WROC, P_LICZBA };
static int32_t prz_y, sam_y; /* where the drawing put the button and the switch (the clicks use them) */

int akt_siec_komunikat(const struct c1_komunikat *k, int fd)
{
    static uint8_t b[C1_OGL_MAKS];
    int zmieniony = 1;
    if (k->typ == C1_KOM_AKT_STAN) {
        st = *k;
    } else if (k->typ == C1_KOM_AKT_ETAP) {
        zmieniony = et.typ != C1_KOM_AKT_ETAP || et.a != k->a || et.c != k->c;
        et = *k;
        if (k->a != C1_AKT_E_NIC)
            pytanie_wroc = 0;
        if (k->a == C1_AKT_E_INSTALUJE || k->a == C1_AKT_E_WRACA)
            akt_galaz_zamknij();
    } else if (k->typ == C1_KOM_AKT_OPIS) {
        ogl_jest = fd >= 0 && c1_memfd_czytaj(fd, b, (size_t)k->a) == 0 && c1_ogloszenie_czytaj(b, (size_t)k->a, &ogl) == 0;
        if (!ogl_jest)
            c1_log(TAG, "aktualizacje: opis wersji odrzucony");
    } else {
        return 0;
    }
    if (zmieniony)
        zalogowany = -1;
    return 1;
}

int akt_siec_widok(void)
{
    return st.typ == C1_KOM_AKT_STAN && (st.e & C1_AKT_FL_DYSK) && !(st.e & C1_AKT_FL_PROBA);
}

/* 0.24.0 (#70): nadzorca has not said yet what the disk holds — no guess about the way of updates */
int akt_siec_sprawdza(void)
{
    return st.typ != C1_KOM_AKT_STAN || (st.e & C1_AKT_FL_SPRAWDZA);
}

/* 0.25.6: a new version runs on trial (rozruch.c confirms it 15 s after the picture, then nadzorca reads the disk again) */
int akt_siec_proba(void)
{
    return st.typ == C1_KOM_AKT_STAN && (st.e & C1_AKT_FL_DYSK) && (st.e & C1_AKT_FL_PROBA);
}

int akt_siec_pendrive(char *buf, size_t n) /* D5: the line under a stick's state, or 0 */
{
    char w[24];
    if (st.typ != C1_KOM_AKT_STAN || !(st.e & C1_AKT_FL_PENDRIVE) || st.c == 0)
        return 0;
    c1_wersja_tekst((uint32_t)st.c, w, sizeof w);
    snprintf(buf, n, T("Jest nowsza wersja C1 %s%s. Nagraj nowy pendrive z wydania na GitHubie."), w,
             st.e & C1_AKT_FL_BETA ? T(" BETA") : "");
    return 1;
}

enum widok { W_SPRAWDZA, W_POBIERA, W_INSTALUJE, W_GOTOWA, W_WROC, W_NAJNOWSZA, W_BRAK_SIECI, W_NIEUDANE, W_ODRZUCONE,
             W_NIGDY, W_ZWLOKA, W_STARE };
/* c1: napis do logu */
static const char *const nazwy[] = { "sprawdzam", "pobieram", "instaluję", "gotowa", "wrócić?", "najnowsza",
                                     "brak połączenia", "nie udało się", "odrzucona", "nie sprawdzano", "zwłoka wydania",
                                     "ogłoszenie za stare" };

static enum widok widok(void)
{
    if (et.a == C1_AKT_E_SPRAWDZA)
        return W_SPRAWDZA;
    if (et.a == C1_AKT_E_POBIERA)
        return W_POBIERA;
    if (et.a == C1_AKT_E_INSTALUJE || et.a == C1_AKT_E_WRACA)
        return W_INSTALUJE;
    if (pytanie_wroc && st.d != 0)
        return W_WROC;
    if (st.b != 0)
        return W_GOTOWA;
    if ((st.e & C1_AKT_FL_ZWLOKA) && st.c != 0) /* 0.13.0 (ADR 0056, D1: A): downloaded, waits out the 20 minutes */
        return W_ZWLOKA;
    return et.c == C1_AKT_W_OK ? W_NAJNOWSZA : et.c == C1_AKT_W_STARE ? W_STARE : et.c == C1_AKT_W_BRAK_SIECI ? W_BRAK_SIECI
           : et.c == C1_AKT_W_NIEUDANE ? W_NIEUDANE : et.c == C1_AKT_W_ODRZUCONE ? W_ODRZUCONE : W_NIGDY;
}

/* The main button of the view: its label, NULL none. */
static const char *etykieta(void)
{
    switch (widok()) {
    case W_GOTOWA: return T("Zainstaluj i uruchom ponownie");
    case W_WROC: return T("Wróć i uruchom ponownie");
    case W_ZWLOKA: return T("Zainstaluj teraz"); /* 0.14.6 (ADR 0074): the user's choice, without the rest of the waiting */
    case W_SPRAWDZA:
    case W_POBIERA:
    case W_INSTALUJE: return NULL;
    default: return T("Sprawdź teraz");
    }
}

static int przycisk(int i, struct c1_przycisk *p)
{
    static char wroc[48];
    char w[16];
    memset(p, 0, sizeof *p);
    if (i == P_GLOWNY) {
        p->etykieta = etykieta();
        p->styl = widok() == W_GOTOWA || widok() == W_WROC ? C1_PRZ_GLOWNY : C1_PRZ_ZWYKLY;
    } else if (i == P_WROC && st.d != 0 && widok() != W_WROC && widok() != W_INSTALUJE && widok() != W_POBIERA) {
        c1_wersja_tekst((uint32_t)st.d, w, sizeof w);
        snprintf(wroc, sizeof wroc, T("Wróć do poprzedniej wersji (%s)"), w);
        p->etykieta = wroc;
        p->styl = C1_PRZ_ZWYKLY;
    }
    if (p->etykieta == NULL)
        return 0;
    p->x = i == P_GLOWNY ? TRESC_X : TRESC_X + c1_tekst_szer(C1_CZ_TEKST_MOCNA, etykieta() ? etykieta() : "") + 56;
    p->y = prz_y;
    p->h = PRZ_H;
    p->w = c1_tekst_szer(C1_CZ_TEKST_MOCNA, p->etykieta) + 40;
    return 1;
}

/* A paragraph broken into lines of at most `szer` px (at spaces); the y after it. */
static int32_t akapit(struct c1_obraz *o, int32_t y, const char *t, uint32_t kolor, int32_t szer)
{
    char w[C1_OGL_TEKST_MAKS + 1], prob[C1_OGL_TEKST_MAKS + 1];
    size_t n = 0, i = 0, dl = strlen(t);
    w[0] = '\0';
    while (i <= dl) {
        size_t j = i;
        while (j < dl && t[j] != ' ')
            j++;
        snprintf(prob, sizeof prob, "%s%s%.*s", w, n ? " " : "", (int)(j - i), t + i);
        if (n > 0 && c1_tekst_szer(C1_CZ_MALA, prob) > szer) {
            c1_tekst(o, C1_CZ_MALA, TRESC_X, y, w, kolor, szer);
            y += WIERSZ;
            snprintf(w, sizeof w, "%.*s", (int)(j - i), t + i);
        } else {
            memcpy(w, prob, strlen(prob) + 1);
        }
        n = 1;
        i = j + 1;
    }
    if (w[0] != '\0')
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y, w, kolor, szer), y += WIERSZ;
    return y;
}

/* What the waiting version changes (D13): each version newer than the running one, the newest first. */
static int32_t opisy(struct c1_obraz *o, const struct c1_motyw *m, int32_t y, int32_t szer)
{
    struct c1_ogl_wybor w;
    char v[16];
    int i;
    if (!ogl_jest)
        return y;
    c1_ogl_wybierz(&ogl, (uint32_t)st.a, &w);
    for (i = 0; i < w.n && y < 292; i++) {
        c1_wersja_tekst(w.w[i].wersja, v, sizeof v);
        c1_tekst(o, C1_CZ_MALA_MOCNA, TRESC_X, y, v, c1_kolor(m->tekst, 255), 0);
        y = akapit(o, y + WIERSZ, w.w[i].tekst, c1_kolor(m->tekst2, 255), szer) + 6;
    }
    if (w.wczesniejsze)
        y = akapit(o, y, T("oraz wcześniejsze zmiany."), c1_kolor(m->tekst2, 255), szer);
    if (!akt_galaz_pytanie())
        c1_el(C1_EL_ZMIENNE, "Opis wersji", TRESC_X - 4, y - 200 < 0 ? 0 : y - 200, szer + 8, 200, 0);
    return y;
}

static void postep(struct c1_obraz *o, const struct c1_motyw *m, int32_t y, int32_t szer)
{
    int32_t p = et.b;
    c1_zaokraglony(o, (float)TRESC_X, (float)y, (float)szer, 8, 4, c1_kolor(m->tekst, 24));
    if (p > 0)
        c1_zaokraglony(o, (float)TRESC_X, (float)y, (float)(szer * p / 100 < 8 ? 8 : szer * p / 100), 8, 4,
                       c1_kolor(m->akcent, 255));
}

/* The first sentence and the small lines of the view; the y after them. */
static int32_t zdania(struct c1_obraz *o, const struct c1_motyw *m, int32_t y, int32_t szer)
{
    char t[160], w[24], d[16];
    const char *dop = st.e & C1_AKT_FL_BETA ? T(" BETA") : "";
    enum widok v = widok();
    struct c1_data kiedy;
    c1_wersja_tekst((uint32_t)(st.b ? st.b : st.c), w, sizeof w);
    c1_wersja_tekst((uint32_t)st.d, d, sizeof d);
    switch (v) {
    case W_SPRAWDZA: snprintf(t, sizeof t, T("Sprawdzam, czy jest nowa wersja C1…")); break;
    case W_POBIERA: snprintf(t, sizeof t, T("Pobieram C1 %s%s… %d %%"), w, dop, (int)et.b); break;
    case W_INSTALUJE: snprintf(t, sizeof t, T("Zapisuję… %d %%. Potem komputer uruchomi się ponownie."), (int)et.b); break;
    case W_GOTOWA: snprintf(t, sizeof t, T("C1 %s%s jest gotowa do instalacji."), w, dop); break;
    case W_WROC: snprintf(t, sizeof t, T("Wrócić do C1 %s? Komputer uruchomi się ponownie."), d); break;
    case W_NAJNOWSZA: /* 0.10.7 step 5: C1's own local time — musl's localtime_r opened /etc/localtime (code 159) */
        c1_czas_lokalny(et.d, &kiedy);
        snprintf(t, sizeof t, T("Sprawdzono o %02d:%02d. Masz najnowszą wersję."), kiedy.godzina, kiedy.minuta);
        break;
    case W_BRAK_SIECI: snprintf(t, sizeof t, T("Nie udało się sprawdzić (brak połączenia).")); break;
    case W_NIEUDANE: snprintf(t, sizeof t, T("Nie udało się sprawdzić, czy jest nowa wersja.")); break;
    case W_ODRZUCONE: snprintf(t, sizeof t, T("Przyszło ogłoszenie bez podpisu C1. Odrzucone.")); break;
    case W_ZWLOKA: snprintf(t, sizeof t, T("C1 %s%s jest pobrana. Za kilka minut będzie gotowa."), w, dop); break;
    case W_STARE: snprintf(t, sizeof t, T("Nie mogę sprawdzić, czy masz najnowszą wersję.")); break;
    default: snprintf(t, sizeof t, T("C1 sprawdza nowe wersje, gdy jest połączenie z internetem.")); break;
    }
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TRESC_X, y, t, c1_kolor(m->tekst, 255), szer);
    if (v == W_POBIERA || v == W_INSTALUJE) {
        postep(o, m, y + 14, szer);
        if (!akt_galaz_pytanie())
            c1_el(C1_EL_ZMIENNE, "Postęp", TRESC_X - 4, y - 18, szer + 8, 40, 0);
        return y + 52;
    }
    y += 24;
    if (v == W_GOTOWA) {
        y = opisy(o, m, y, szer);
        if (st.e & C1_AKT_FL_NOWA_LINIA)
            y = akapit(o, y, T("Nowe jądro Linux. Jeśli coś przestanie działać, wróć do poprzedniej wersji."),
                       c1_kolor(m->akcent_tekst, 255), szer);
    } else if (v == W_WROC) {
        y = akapit(o, y, T("Wersja, z której wrócisz, nie będzie proponowana ponownie. Dopiero następna."),
                   c1_kolor(m->tekst2, 255), szer);
    } else if (v == W_ZWLOKA) { /* 0.13.0 (D1: A): why it waits */
        y = akapit(o, y, T("Nowa wersja czeka 20 minut od pojawienia się. Gdyby ktoś wydał ją bez zgody, w tym czasie "
                         "można ją zatrzymać. Potem C1 sprawdzi ją jeszcze raz. „Zainstaluj teraz” nie czeka: instaluje "
                         "od razu i uruchamia komputer ponownie."), c1_kolor(m->tekst2, 255), szer);
    } else if (v == W_STARE) { /* 0.13.0 (T1): an announcement signed more than 7 days ago */
        y = akapit(o, y, T("Informacja o wydaniach jest starsza niż 7 dni. C1 spróbuje ponownie później."),
                   c1_kolor(m->tekst2, 255), szer);
    } else if ((v == W_NAJNOWSZA || v == W_NIGDY) && !akt_galaz_pytanie()) {
        c1_el(C1_EL_ZMIENNE, "Czas sprawdzenia", TRESC_X - 4, y - 42, szer + 8, 24, 0);
    }
    return y + 8;
}

static void loguj(void)
{
    struct c1_przycisk p;
    int v = (int)widok(), jest = przycisk(P_GLOWNY, &p);
    if (v == zalogowany)
        return;
    zalogowany = v;
    c1_log(TAG, "aktualizacje: sieć — %s (działa %d, czeka %d, nowsza %d, poprzednia %d, sam %d, gałąź %s); przycisk %d,%d",
           nazwy[v], (int)st.a, (int)st.b, (int)st.c, (int)st.d, !!(st.e & C1_AKT_FL_SAM),
           st.e & C1_AKT_FL_BETA ? "Beta" : "Główna", jest ? p.x + p.w / 2 : -1, jest ? p.y + PRZ_H / 2 : -1);
}

void akt_siec_rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t y)
{
    int32_t szer = apl.szer - TRESC_X - 28;
    int beta = !!(st.e & C1_AKT_FL_BETA), d3 = !!(st.e & C1_AKT_FL_WERSJA_BETA) && !beta;
    char w[16] = "";
    struct c1_przycisk p;
    int i;
    if (st.a != 0)
        c1_wersja_tekst((uint32_t)st.a, w, sizeof w);
    y = zdania(o, m, y, szer);
    prz_y = y;
    for (i = P_GLOWNY; i <= P_WROC; i++)
        if (i != P_SAM && przycisk(i, &p))
            c1_przycisk(o, m, &p, C1_CZ_TEKST_MOCNA, hover == i, 1);
    akt_galaz_rysuj(o, m, beta, d3, w);
    sam_y = akt_galaz_sam_y(d3); /* the switch at the foot of the section, under "Gałąź aktualizacji" */
    c1_przelacznik(o, m, TRESC_X, sam_y, !!(st.e & C1_AKT_FL_SAM), 0);
    c1_tekst(o, C1_CZ_TEKST, TRESC_X + 48, sam_y + 15, T("Sprawdzaj sam"), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, TRESC_X + 172, sam_y + 15, T("po połączeniu z internetem i co 6 godzin; instaluje dopiero po Twojej zgodzie"),
             c1_kolor(m->tekst2, 255), szer - 172);
    c1_el(C1_EL_PRZYCISK, "Sprawdzaj sam", TRESC_X, sam_y, 160, 20, st.e & C1_AKT_FL_SAM ? C1_EL_WYBRANY : 0);
    akt_galaz_nakladka(o, m); /* last: over the rest of the window */
    loguj();
}

int akt_siec_otwarte(void)
{
    return akt_galaz_otwarte();
}

int akt_siec_zamknij(void)
{
    return akt_galaz_zamknij();
}

int akt_siec_najechanie(int32_t x, int32_t y)
{
    struct c1_przycisk p;
    int h = -1, i, z = 0;
    if (akt_galaz_otwarte()) {
        z = hover != -1;
        hover = -1;
        return akt_galaz_najechanie(x, y) || z;
    }
    z = akt_galaz_najechanie(x, y);
    for (i = P_GLOWNY; i <= P_WROC && x >= 0; i++)
        if (i != P_SAM && przycisk(i, &p) && c1_przycisk_pod(&p, 1, x, y) == 0)
            h = i;
    if (h != hover) {
        hover = h;
        z = 1;
    }
    return z;
}

static void prosba(int a)
{
    aktualizacje_wyslij(c1_komunikat_nowy(C1_KOM_AKT_PROSBA, 0, a, 0, 0, 0, 0));
}

int akt_siec_klik(int32_t x, int32_t y)
{
    struct c1_przycisk p;
    int nowa = -1;
    if (widok() != W_INSTALUJE && akt_galaz_klik(x, y, !!(st.e & C1_AKT_FL_BETA), &nowa)) {
        if (nowa == C1_GALAZ_BETA || nowa == C1_GALAZ_GLOWNA) {
            int na_bete = nowa == C1_GALAZ_BETA;
            c1_log(TAG, "aktualizacje: gałąź → %s", na_bete ? "Beta" : "Główna");
            prosba(na_bete ? C1_AKT_P_GALAZ_BETA : C1_AKT_P_GALAZ_GLOWNA);
            st.e = na_bete ? (st.e | C1_AKT_FL_BETA) : (st.e & ~C1_AKT_FL_BETA);
            zalogowany = -1;
        }
        return 1;
    }
    if (x >= TRESC_X && x < TRESC_X + 160 && y >= sam_y && y < sam_y + 20) {
        c1_log(TAG, "aktualizacje: „Sprawdzaj sam” %s", st.e & C1_AKT_FL_SAM ? "wyłączam" : "włączam");
        prosba(st.e & C1_AKT_FL_SAM ? C1_AKT_P_SAM_WYL : C1_AKT_P_SAM_WL);
        st.e ^= C1_AKT_FL_SAM; /* at once; nadzorca's AKT_STAN says it again */
        return 1;
    }
    if (przycisk(P_WROC, &p) && c1_przycisk_pod(&p, 1, x, y) == 0) {
        pytanie_wroc = 1;
        c1_log(TAG, "aktualizacje: pytanie o powrót do poprzedniej wersji");
        return 1;
    }
    if (!przycisk(P_GLOWNY, &p) || c1_przycisk_pod(&p, 1, x, y) != 0)
        return 0;
    switch (widok()) {
    case W_GOTOWA: c1_log(TAG, "aktualizacje: zainstaluj"); prosba(C1_AKT_P_ZAINSTALUJ); break;
    case W_ZWLOKA: c1_log(TAG, "aktualizacje: zainstaluj teraz (bez czekania)"); prosba(C1_AKT_P_ZAINSTALUJ_TERAZ); break;
    case W_WROC: c1_log(TAG, "aktualizacje: wróć do poprzedniej wersji"); pytanie_wroc = 0; prosba(C1_AKT_P_WROC); break;
    default: c1_log(TAG, "aktualizacje: sprawdź teraz"); prosba(C1_AKT_P_SPRAWDZ); break;
    }
    hover = -1;
    return 1;
}
