/* C1 gui — a new version waits for "Zainstaluj" (0.10.5 step 2b, ADR 0046). nadzorca says what waits (AKT_STAN b, fd 5)
 * and gives the announcement the writing program accepted (AKT_OPIS: a sealed memfd, read again here with
 * c1_ogloszenie_czytaj). The user hears of it once per start of gui, and after a download: the notification "Jest nowa
 * wersja C1" (powiadomienia.c, ADR 0128) with "Zainstaluj" (AKT_PROSBA to nadzorca: the writing program, then a restart)
 * and "Później" (it waits under the bell, the dot at Start stays). C1 draws it: no zone can imitate its buttons there. */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_manifest.h"
#include "c1_memfd.h"
#include "c1_ogloszenie.h"

static int32_t czeka, dziala, flagi, pokazana; /* AKT_STAN b, a, e; the version the user was told of */
static struct c1_ogloszenie ogl;
static int ogl_jest;

int akt_czeka(void)
{
    return czeka != 0;
}

/* What the notification says (powiadomienia.c): the version, and with the newest description of what waits. */
void akt_opis(char *wersja, size_t nw, char *opis, size_t no)
{
    const char *beta = flagi & C1_AKT_FL_BETA ? T(" BETA") : "";
    struct c1_ogl_wybor w = { .n = 0 };
    char t[24];
    c1_wersja_tekst((uint32_t)czeka, t, sizeof t);
    snprintf(wersja, nw, "C1 %s%s", t, beta);
    if (ogl_jest)
        c1_ogl_wybierz(&ogl, (uint32_t)dziala, &w);
    if (w.n > 0)
        snprintf(opis, no, "%s%s: %s", t, beta, w.w[0].tekst);
    else
        snprintf(opis, no, T("C1 %s%s jest gotowa do instalacji."), t, beta);
}

void akt_zainstaluj(void)
{
    c1_log(TAG, "powiadomienie (nowa wersja): Zainstaluj");
    do_nadzorcy(c1_komunikat_nowy(C1_KOM_AKT_PROSBA, 0, C1_AKT_P_ZAINSTALUJ, 0, 0, 0, 0));
}

/* AKT_STAN and AKT_OPIS from nadzorca (pasek_gorny.c reads fd 5). */
void akt_komunikat(const struct c1_komunikat *m, int fd)
{
    static uint8_t b[C1_OGL_MAKS];
    if (m->typ == C1_KOM_AKT_OPIS) {
        ogl_jest = fd >= 0 && c1_memfd_czytaj(fd, b, (size_t)m->a) == 0 && c1_ogloszenie_czytaj(b, (size_t)m->a, &ogl) == 0;
        pigulki.brudna = 1; /* a card that shows gets its words */
        return;
    }
    if (m->typ != C1_KOM_AKT_STAN)
        return;
    int zmiana = m->b != czeka;
    czeka = m->b;
    dziala = m->a;
    flagi = m->e;
    if (zmiana)
        rysuj_dok(); /* the dot at Start */
    if (czeka == 0) {
        powiad_wersja(0);
    } else if (czeka != pokazana && !(flagi & C1_AKT_FL_PROBA)) {
        pokazana = czeka;
        powiad_wersja(1);
    }
}
