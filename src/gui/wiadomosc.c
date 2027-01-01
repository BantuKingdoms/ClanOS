/* C1 gui — a short message at the bottom right of the screen (0.28.5, ADR 0104 p. 2, 3): a file from a zone went to
 * Pliki by itself — "Zapisano w Pobranych", its name, "Otwórz w…" and "Pokaż w Plikach"; or its new version could not go
 * into the original (it changed in C1 meanwhile, or is gone) and is a file of its own. It takes no focus and asks
 * nothing: it goes after POKAZ_S (not while the pointer is on it), with × or when one of its buttons was used. The next
 * file replaces it, or — within its time — makes it "Zapisano 3 pliki w Pobranych". Its own small surface, made when it
 * shows and given back when it goes. 0.29.0: the same place for a short message of C1 itself (wiadomosc_tekst: the
 * computer did not fall asleep) — an icon, two lines and ×. The log: numbers only. */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_teraz.h"
#include "powitanie.h"

#define SZER 380
#define WYS 112
#define PAD 16
#define POKAZ_S 8.0

struct c1_powierzchnia wiadomosc;
static struct plik_okna plik;
static int ile, hover = -1; /* files it tells of (0: it does not show); the button under the pointer */
static double do_kiedy;
static struct { /* a message of C1 itself; tytul NULL: it tells of files */
    enum c1_ikona ikona;
    const char *tytul, *opis;
} wlasna;

enum { W_POKAZ = 0, W_OTWORZ, W_ZAMKNIJ, W_PRZYCISKOW };

/* The buttons: "Otwórz w…" only for one file. */
static void przyciski(struct c1_przycisk p[W_PRZYCISKOW])
{
    p[W_POKAZ] = (struct c1_przycisk){ 0, WYS - 44, 0, wlasna.tytul == NULL ? 32 : 0, T("Pokaż w Plikach"), C1_PRZ_ZWYKLY };
    p[W_OTWORZ] = (struct c1_przycisk){ 0, WYS - 44, 0, ile == 1 && wlasna.tytul == NULL ? 32 : 0, T("Otwórz w…"), C1_PRZ_GLOWNY };
    p[W_ZAMKNIJ] = (struct c1_przycisk){ SZER - 36, 8, 28, 28, "", C1_PRZ_CICHY };
    for (int i = W_POKAZ; i <= W_OTWORZ; i++)
        p[i].w = c1_tekst_szer(C1_CZ_MALA_MOCNA, p[i].etykieta) + 24;
    p[W_OTWORZ].x = SZER - PAD - p[W_OTWORZ].w;
    p[W_POKAZ].x = (ile == 1 ? p[W_OTWORZ].x - 8 : SZER - PAD) - p[W_POKAZ].w;
}

static void tytul(char *b, size_t n)
{
    if (wlasna.tytul != NULL)
        snprintf(b, n, "%s", wlasna.tytul);
    else if (plik.gdzie == C1_POB_GDZIE_OBOK)
        snprintf(b, n, "%s", T("Zapisano jako osobny plik"));
    else if (ile == 1)
        snprintf(b, n, "%s", T("Zapisano w Pobranych"));
    else
        snprintf(b, n, T("Zapisano %d %s w Pobranych"), ile, c1_odmiana(ile, TS("plik"), TS("pliki"), TS("plików")));
}

void rysuj_wiadomosc(void)
{
    const struct c1_motyw *m = motyw();
    struct c1_obraz *o = ile > 0 ? c1_pow_rysuj(&wiadomosc) : NULL;
    struct c1_przycisk p[W_PRZYCISKOW];
    char t[96];
    if (o == NULL)
        return;
    c1_el_od_nowa(&wiadomosc, "Wiadomość"); /* c1: opis ekranu */
    tlo_panelu(o, SZER, WYS);
    przyciski(p);
    tytul(t, sizeof t);
    c1_ikona(o, wlasna.tytul != NULL ? wlasna.ikona : ikona_typu(plik.typ), MARG + PAD, MARG + 16, 20, c1_kolor(m->akcent_tekst, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, MARG + PAD + 32, MARG + 27, t, c1_kolor(m->tekst, 255), SZER - 2 * PAD - 60);
    c1_tekst(o, C1_CZ_MALA, MARG + PAD + 32, MARG + 48,
             wlasna.tytul != NULL ? wlasna.opis : plik.gdzie == C1_POB_GDZIE_OBOK ? T("Oryginał zmienił się w Plikach albo go nie ma.") : plik.nazwa,
             c1_kolor(m->tekst2, 255), SZER - 2 * PAD - 32);
    for (int i = 0; i < W_PRZYCISKOW; i++)
        p[i].x += MARG, p[i].y += MARG;
    if (wlasna.tytul == NULL)
        c1_przycisk(o, m, &p[W_POKAZ], C1_CZ_MALA_MOCNA, hover == W_POKAZ, 1);
    if (ile == 1 && wlasna.tytul == NULL)
        c1_przycisk(o, m, &p[W_OTWORZ], C1_CZ_MALA_MOCNA, hover == W_OTWORZ, 1);
    if (hover == W_ZAMKNIJ)
        c1_zaokraglony(o, (float)p[W_ZAMKNIJ].x, (float)p[W_ZAMKNIJ].y, 28, 28, 8, c1_kolor(m->najechanie, 255));
    c1_ikona(o, C1_IK_ZAMKNIJ, (float)p[W_ZAMKNIJ].x + 6, (float)p[W_ZAMKNIJ].y + 6, 16, c1_kolor(m->tekst2, 255));
    c1_el(C1_EL_PRZYCISK, "Zamknij", p[W_ZAMKNIJ].x, p[W_ZAMKNIJ].y, 28, 28, 0);
    c1_pow_zatwierdz(&k, &wiadomosc);
}

void wiadomosc_zamknij(void)
{
    if (ile == 0)
        return;
    ile = 0;
    hover = -1;
    memset(&wlasna, 0, sizeof wlasna);
    c1_pow_usun(&k, &wiadomosc);
}

static void pokaz(int nowa) /* above the bottom bar, at the right edge */
{
    do_kiedy = c1_teraz() + POKAZ_S;
    if (nowa)
        c1_pow_utworz(&k, &wiadomosc, P_WIADOMOSC, SZER + 2 * MARG, WYS + 2 * MARG, C1_POW_PANEL,
                      k.szer_ekranu - 16 - SZER - MARG, dok_y + MARG - 12 - WYS - MARG);
    wiadomosc.brudna = 1;
}

void wiadomosc_tekst(enum c1_ikona ikona, const char *tytul_, const char *opis)
{
    int nowa = ile == 0;
    if (powitanie_trwa())
        return;
    ile = 1;
    wlasna.ikona = ikona, wlasna.tytul = tytul_, wlasna.opis = opis;
    pokaz(nowa);
}

void wiadomosc_plik(const struct plik_okna *p)
{
    int nowa = ile == 0;
    if (powitanie_trwa())
        return;
    nowa |= wlasna.tytul != NULL;
    ile = nowa || p->gdzie != C1_POB_GDZIE_POBRANE || plik.gdzie != C1_POB_GDZIE_POBRANE ? 1 : ile + 1;
    plik = *p;
    pokaz(nowa && wlasna.tytul == NULL);
    memset(&wlasna, 0, sizeof wlasna);
    c1_log(TAG, "wiadomość: plik %u zapisany (%s), razem %d", p->id, p->gdzie == C1_POB_GDZIE_OBOK ? "obok oryginału" : "Pobrane",
           ile);
}

void wskaznik_wiadomosc(const struct c1_komunikat *m)
{
    struct c1_przycisk p[W_PRZYCISKOW];
    int nad;
    if (ile == 0)
        return;
    przyciski(p);
    nad = m->c == C1_WSK_WYJSCIE ? -1 : c1_przycisk_pod(p, W_PRZYCISKOW, m->a - MARG, m->b - MARG);
    do_kiedy = c1_teraz() + (m->c == C1_WSK_WYJSCIE ? POKAZ_S / 2 : 3600.0); /* the pointer on it: it stays */
    if (nad != hover) {
        hover = nad;
        wiadomosc.brudna = 1;
    }
    if (m->c != C1_WSK_PUSZCZENIE || m->d != C1_PRZYCISK_LEWY || nad < 0)
        return;
    if (nad == W_POKAZ)
        otworz_pliki(plik.id, C1_PLIKI_MIEJSCE);
    else if (nad == W_OTWORZ) /* the menu at the button, upwards */
        okno_otworz_w(plik.id, plik.typ, k.szer_ekranu - 16 - PAD, dok_y + MARG - 12 - 44);
    wiadomosc_zamknij();
}

/* How soon the loop must come back (ms; -1: it does not show); closes it when its time is up. */
int wiadomosc_czas_ms(double teraz)
{
    if (ile == 0)
        return -1;
    if (teraz >= do_kiedy) {
        wiadomosc_zamknij();
        return -1;
    }
    return (int)((do_kiedy - teraz) * 1000.0) + 1;
}
