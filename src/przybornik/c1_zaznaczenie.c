/* C1 przybornik — the selection of many entries (c1_zaznaczenie.h). */
#include <linux/input-event-codes.h>
#include <string.h>

#include "c1_zaznaczenie.h"

void c1_zazn_wyczysc(struct c1_zaznaczenie *z)
{
    z->n = 0;
    z->kotwica = 0;
}

int c1_zazn_jest(const struct c1_zaznaczenie *z, uint32_t id)
{
    for (int i = 0; i < z->n; i++)
        if (z->id[i] == id)
            return 1;
    return 0;
}

static void dodaj(struct c1_zaznaczenie *z, uint32_t id)
{
    if (id != 0 && z->n < C1_ZAZN_MAKS && !c1_zazn_jest(z, id))
        z->id[z->n++] = id;
}

void c1_zazn_jeden(struct c1_zaznaczenie *z, uint32_t id)
{
    c1_zazn_wyczysc(z);
    dodaj(z, id);
    z->kotwica = id;
}

void c1_zazn_przelacz(struct c1_zaznaczenie *z, uint32_t id)
{
    for (int i = 0; i < z->n; i++)
        if (z->id[i] == id) {
            z->id[i] = z->id[--z->n];
            z->kotwica = id;
            return;
        }
    dodaj(z, id);
    z->kotwica = id;
}

void c1_zazn_zakres(struct c1_zaznaczenie *z, const uint32_t *kolejnosc, int n, uint32_t id, int dodaj_do)
{
    int a = -1, b = -1;
    for (int i = 0; i < n; i++) {
        if (kolejnosc[i] == z->kotwica)
            a = i;
        if (kolejnosc[i] == id)
            b = i;
    }
    if (b < 0)
        return;
    if (a < 0) { /* no anchor shown: a click */
        c1_zazn_jeden(z, id);
        return;
    }
    if (!dodaj_do) { /* the order shown has every entry once: copied as it is (Shift over 16 384 rows) */
        z->n = (a < b ? b - a : a - b) + 1;
        memcpy(z->id, kolejnosc + (a < b ? a : b), (size_t)z->n * sizeof z->id[0]);
        return;
    }
    for (int i = a < b ? a : b; i <= (a < b ? b : a); i++)
        dodaj(z, kolejnosc[i]);
}

void c1_zazn_wszystko(struct c1_zaznaczenie *z, const uint32_t *kolejnosc, int n)
{
    uint32_t k = z->kotwica;
    z->n = n < C1_ZAZN_MAKS ? n : C1_ZAZN_MAKS; /* every entry once: no need to look for doubles */
    memcpy(z->id, kolejnosc, (size_t)z->n * sizeof z->id[0]);
    z->kotwica = k;
}

int c1_zazn_przytnij(struct c1_zaznaczenie *z, int (*jest)(uint32_t id))
{
    int j = 0;
    for (int i = 0; i < z->n; i++)
        if (jest(z->id[i]))
            z->id[j++] = z->id[i];
    z->n = j;
    if (z->kotwica != 0 && !jest(z->kotwica))
        z->kotwica = 0;
    return j;
}

int c1_zazn_wiersz_klawisza(unsigned kod, int teraz, int n, int widac)
{
    int w, strona = widac > 1 ? widac - 1 : 1; /* a page keeps one row of the one before */
    switch (kod) {
    case KEY_DOWN: w = teraz + 1; break;
    case KEY_UP: w = teraz < 0 ? 0 : teraz - 1; break;
    case KEY_PAGEDOWN: w = teraz < 0 ? 0 : teraz + strona < n ? teraz + strona : n - 1; break;
    case KEY_PAGEUP: w = teraz > strona ? teraz - strona : 0; break;
    case KEY_HOME: w = 0; break;
    case KEY_END: w = n - 1; break;
    default: return -1;
    }
    return w >= 0 && w < n ? w : -1;
}
