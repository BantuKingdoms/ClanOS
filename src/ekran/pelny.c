/* C1 ekran — the full screen of a zone's window (0.11.0 step 1; the owner's D1: sketch A). The browser in a zone asks
 * for it (F11, a film's "full screen": PELNY_EKRAN from its VMM); ekran agrees only for the window with the focus and
 * only right after the user's gesture in it (a press or a key ekran gave that window, at most GEST_S ago — a zone
 * cannot take the whole screen by itself, and after C1 ended it, not again without a new gesture). Then the window's
 * picture is the whole screen: no C1 frame, no bars (its layer is above the panels, scena.c), ROZMIAR of the screen's
 * size to the VMM (rozmiar.c). What C1 draws over it, and the zone cannot cover (RYZYKA R26): for PIGULKA_S a pill at the
 * top "<title> · <session> · pełny ekran: Esc, aby wyjść", and C1's title bar sliding in when the pointer touches the
 * top edge, with the button "Zakończ pełny ekran". It ends: that button, the zone leaving it (Esc in the browser:
 * PELNY_EKRAN a=0), Alt+Tab or the Start key (the shell's switcher and menu are panels — under the full screen), the
 * focus going to another window, a panel of the shell shown, the window closed. After the end the window has its size
 * from before (normal or maximized); the full screen is never saved. Part of ekran (ekran.h). */
#include <stdio.h>

#include "ekran.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_okno.h"
#include "c1_rysuj.h"

#define GEST_S 10.0    /* the user's gesture in the window opens the full screen for so long */
#define PIGULKA_S 4.0  /* the pill shows for so long after the start */
#define PIGULKA_Y 16
#define PIGULKA_WYS 36
#define CHOWAJ_Y (C1_STREFA_TYTUL + 24) /* the pointer this low: C1's bar slides out */
#define PRZYCISK_WYS 28
#define PRZYCISK_TEKST T("Zakończ pełny ekran")

struct pelny {
    int okno;       /* the window in full screen (-1: none) */
    double od;      /* since when (c1_teraz) */
    int pigulka;    /* the pill shows */
    int pasek;      /* C1's bar shows (the pointer touched the top edge) */
    int najechany;  /* the pointer is on its button */
};
static struct pelny f = { -1, 0, 0, 0, 0 };

int pelny_jest(const struct pow *p)
{
    return f.okno >= 0 && p == &s.p[f.okno];
}

int pelny_trwa(void)
{
    return f.okno >= 0;
}

int pelny_rysuje(void)
{
    return f.okno >= 0 && (f.pigulka || f.pasek);
}

/* Its button on C1's bar in interface px (0.21.0 step 6: the bar is drawn at the screen's scale, its corner the
 * screen's — skala.c); on the screen: na_ekranie(0, 0, …). */
static struct prost przycisk(void)
{
    int32_t w = szer_tekstu(C1_CZ_TEKST, PRZYCISK_TEKST) + 24;
    return (struct prost){ na_interfejs(s.W) - 16 - w, (C1_STREFA_TYTUL - PRZYCISK_WYS) / 2, w, PRZYCISK_WYS };
}

static struct prost przycisk_na_ekranie(void)
{
    struct prost b = przycisk();
    return na_ekranie(0, 0, b.x, b.y, b.w, b.h);
}

static void tekst_okna(const struct pow *p, char *b, size_t n, int z_pomoca)
{
    const char *sesja = strefa_sesja(p);
    snprintf(b, n, "%s%s%s%s", c1_t(c1_strefa(s.kl[p->kl].apl)->tytul), sesja[0] ? " · " : "", sesja,
             z_pomoca ? T(" · pełny ekran: Esc, aby wyjść") : "");
}

static void uszkodz_gore(void)
{
    uszkodz(0, 0, s.W, na_ekran(PIGULKA_Y + PIGULKA_WYS + 4 > C1_STREFA_TYTUL ? PIGULKA_Y + PIGULKA_WYS + 4 : C1_STREFA_TYTUL));
}

void pelny_gest(int i)
{
    if (i >= 0 && okno_strefy(&s.p[i]))
        s.p[i].gest_t = c1_teraz();
}

/* PELNY_EKRAN from the VMM of window i: a = 1 asks for it, 0 left it. A refusal is only logged (the zone is not told:
 * its browser keeps its own "full screen" inside the window until Esc, or until C1 gives it a new size). */
void pelny_prosba(int i, int a)
{
    struct pow *p = &s.p[i];
    if (!a) {
        if (f.okno == i)
            pelny_koniec("strefa wyszła sama");
        return;
    }
    if (f.okno == i)
        return;
    if (i != s.fokus || p->zmin || logowanie() >= 0 || kurtyna_zablokowane() || zabezpieczenia() >= 0 || wylaczanie_trwa() || rozmiar_trwa() ||
        p->gest_t <= 0 || c1_teraz() - p->gest_t > GEST_S) {
        c1_log(TAG, "pełny ekran: okno %u — odmowa (%s)", p->okno,
               i != s.fokus || p->zmin ? "bez fokusu" : p->gest_t <= 0 || c1_teraz() - p->gest_t > GEST_S
                                                         ? "bez gestu użytkownika" : "C1 zajęty");
        return;
    }
    if (f.okno >= 0)
        pelny_koniec("inne okno");
    p->gest_t = 0; /* once: after the end, not again without a new gesture */
    f = (struct pelny){ i, c1_teraz(), 1, 0, 0 };
    if (s.strefa_okno == i)
        s.strefa_okno = -1;
    rozmiar_pelny(i, 1);
    c1_log(TAG, "pełny ekran: okno %u — wejście (%dx%d)", p->okno, (int)s.W, (int)s.H);
    uszkodz_gore();
}

void pelny_koniec(const char *powod)
{
    int i = f.okno;
    if (i < 0)
        return;
    uszkodz(0, 0, s.W, s.H);
    f = (struct pelny){ -1, 0, 0, 0, 0 };
    if (s.p[i].uzyta) {
        rozmiar_pelny(i, 0);
        c1_log(TAG, "pełny ekran: okno %u — koniec (%s)", s.p[i].okno, powod);
    }
}

void pelny_fokus(int i)
{
    if (f.okno >= 0 && i != f.okno)
        pelny_koniec("fokus w innym oknie");
}

void pelny_usun(int i)
{
    if (f.okno == i)
        f = (struct pelny){ -1, 0, 0, 0, 0 }; /* the window is gone: nothing to give back */
}

/* The pointer moved (wskaznik.c): C1's bar slides in at the top edge and out lower down. 1: the pointer is on C1's
 * bar — the zone gets nothing. */
int pelny_wskaznik(void)
{
    int pasek = f.pasek, naj = f.najechany;
    struct prost b = przycisk_na_ekranie();
    if (f.okno < 0)
        return 0;
    if (s.y <= 0)
        f.pasek = 1;
    else if (s.y >= na_ekran(CHOWAJ_Y))
        f.pasek = 0;
    f.najechany = f.pasek && s.x >= b.x && s.x < b.x + b.w && s.y >= b.y && s.y < b.y + b.h;
    if (f.pasek && !pasek) {
        f.pigulka = 0;
        c1_log(TAG, "pełny ekran: pasek C1 (zakończ %d,%d)", (int)(b.x + b.w / 2), (int)(b.y + b.h / 2));
    }
    if (f.pasek != pasek || f.najechany != naj)
        uszkodz_gore();
    return f.pasek && s.y < na_ekran(C1_STREFA_TYTUL);
}

/* A press of the left button on C1's bar (wskaznik.c, after pelny_wskaznik said 1): its button ends the full screen. */
void pelny_klik(void)
{
    if (f.najechany)
        pelny_koniec("przycisk C1");
}

/* How soon the loop must come back (the pill goes), -1: no need. Each frame: the pill's time. */
int pelny_czas_ms(void)
{
    double zostalo;
    if (f.okno < 0 || !f.pigulka)
        return -1;
    zostalo = f.od + PIGULKA_S - c1_teraz();
    if (zostalo <= 0) {
        f.pigulka = 0;
        uszkodz_gore();
        c1_log(TAG, "pełny ekran: pigułka schowana po %.1f s", c1_teraz() - f.od);
        return -1;
    }
    return (int)(zostalo * 1000.0) + 1;
}

/* What the pill and the bar are drawn with (element_rysuj, skala.c). */
struct rysunek {
    const struct c1_motyw *m;
    uint32_t kolor;
    const char *t;
};

/* The pill "<title> · <session> · pełny ekran: Esc, aby wyjść", its corner at (x, y) of o. */
static void rysuj_pigulke(struct c1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *r = d;
    int32_t w = c1_tekst_szer(C1_CZ_TEKST, r->t) + 48;
    c1_zaokraglony(o, (float)x, (float)y, (float)w, PIGULKA_WYS, PIGULKA_WYS / 2.0f, c1_kolor(r->m->tlo, 245));
    c1_obrys(o, (float)x + 1, (float)y + 1, (float)w - 2, PIGULKA_WYS - 2, PIGULKA_WYS / 2.0f - 1, 2,
             c1_kolor(r->kolor, 255));
    c1_kolo(o, (float)(x + 21), (float)(y + PIGULKA_WYS / 2), 5, c1_kolor(r->kolor, 255));
    c1_tekst(o, C1_CZ_TEKST, x + 34, y + PIGULKA_WYS / 2 + 5, r->t, c1_kolor(r->m->tekst, 255), 0);
}

/* C1's bar across the top of the screen, the screen's corner at (x, y) of o. */
static void rysuj_pasek(struct c1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *r = d;
    const struct c1_motyw *m = r->m;
    struct prost b = przycisk();
    int32_t bw = c1_tekst_szer(C1_CZ_TEKST, PRZYCISK_TEKST);
    c1_prostokat(o, x, y, na_interfejs(s.W), C1_STREFA_TYTUL, c1_kolor(m->tlo, 255));
    c1_kolo(o, (float)(x + 21), (float)(y + C1_STREFA_TYTUL / 2), 5, c1_kolor(r->kolor, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + 34, y + C1_STREFA_TYTUL / 2 + 5, r->t, c1_kolor(m->tekst, 255), b.x - 50);
    c1_zaokraglony(o, (float)(x + b.x), (float)(y + b.y), (float)b.w, (float)b.h, 8,
                   c1_kolor(f.najechany ? m->zaznaczenie : m->najechanie, 255));
    c1_tekst(o, C1_CZ_TEKST, x + b.x + (b.w - bw) / 2, y + b.y + b.h / 2 + 5, PRZYCISK_TEKST, c1_kolor(m->tekst, 255), 0);
}

/* Into the scene inside k, over the window in full screen: the pill or C1's bar. */
void pelny_rysuj(const struct prost *k)
{
    const struct pow *p;
    char t[160];
    struct rysunek r;
    int32_t w;
    if (!pelny_rysuje())
        return;
    p = &s.p[f.okno];
    tekst_okna(p, t, sizeof t, !f.pasek);
    r = (struct rysunek){ c1_motyw(s.ust[C1_UST_MOTYW]), c1_strefa(s.kl[p->kl].apl)->kolor, t };
    if (f.pasek) {
        element_rysuj(k, (struct prost){ 0, 0, s.W, na_ekran(C1_STREFA_TYTUL) }, 0, 0, rysuj_pasek, &r);
        return;
    }
    w = na_ekran(szer_tekstu(C1_CZ_TEKST, t) + 48);
    element_rysuj(k, (struct prost){ (s.W - w) / 2, na_ekran(PIGULKA_Y), w, na_ekran(PIGULKA_WYS) }, (s.W - w) / 2,
                  na_ekran(PIGULKA_Y), rysuj_pigulke, &r);
}
