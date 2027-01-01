/* C1 przybornik — a part of a window that scrolls (c1_przewijane.h; 0.26.0, ADR 0097). */
#include "c1_przewijane.h"

#include "c1_komunikat.h"
#include "c1_opis_klient.h"
#include "c1_skala.h"
#include "c1_wycinek.h"

#define ZANIK 16     /* px that fade at an edge with more beyond it, as in the Start menu */
#define PASEK_ODST 6 /* the bar beside the content */
#define PASEK_W 3
#define KCIUK_MIN 24

int32_t c1_przewijane_maks(const struct c1_przewijane *p)
{
    return p->tresc > p->wys ? p->tresc - p->wys : 0;
}

static int32_t w_granicach(const struct c1_przewijane *p, int32_t przes)
{
    int32_t maks = c1_przewijane_maks(p);
    return przes < 0 ? 0 : przes > maks ? maks : przes;
}

void c1_przewijane_ustaw(struct c1_przewijane *p, int32_t x, int32_t y, int32_t w, int32_t wys, int32_t tresc)
{
    p->x = x, p->y = y, p->w = w, p->wys = wys;
    p->tresc = tresc;
    p->przes = w_granicach(p, p->przes);
}

int c1_przewijane_ruch(struct c1_przewijane *p, int32_t d, int32_t krok)
{
    int32_t byl = p->przes, suma = d * krok + p->reszta; /* d ≤ C1_PRZEWIN_MAKS: no overflow */
    p->reszta = suma % C1_PRZEWIN_ZABEK;
    p->przes = w_granicach(p, byl + suma / C1_PRZEWIN_ZABEK);
    return p->przes != byl;
}

int32_t c1_przewijane_y(const struct c1_przewijane *p, int32_t y)
{
    return y >= p->y && y < p->y + p->wys ? y - p->y + p->przes : -1;
}

struct c1_obraz c1_przewijane_poczatek(const struct c1_obraz *o, struct c1_przewijane *p)
{
    struct c1_obraz l = c1_wycinek(o, 0, p->y, c1_obraz_szer(o), p->wys);
    int32_t srodek = c1_na_ekran(p->x + p->w / 2);
    p->tlo = srodek >= 0 && srodek < (int32_t)l.szer ? l.px[srodek] : 0;
    c1_el_widok(p->y, p->wys);
    return l;
}

void c1_przewijane_koniec(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_przewijane *p)
{
    int32_t maks = c1_przewijane_maks(p), kciuk;
    struct c1_obraz l;
    c1_el_widok(0, 0);
    if (maks == 0)
        return;
    l = c1_wycinek(o, p->x, p->y, p->w, p->wys);
    c1_zanik(&l, p->tlo, p->przes > 0, p->przes < maks, ZANIK);
    kciuk = p->wys * p->wys / p->tresc;
    kciuk = kciuk < KCIUK_MIN ? KCIUK_MIN : kciuk;
    c1_zaokraglony(o, (float)(p->x + p->w + PASEK_ODST), (float)(p->y + (p->wys - kciuk) * p->przes / maks), PASEK_W,
                   (float)kciuk, PASEK_W / 2.0f, c1_kolor(m->tekst3, 140));
}
