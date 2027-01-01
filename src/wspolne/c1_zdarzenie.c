#include "c1_zdarzenie.h"

#include <string.h>

static int w(int v, int min, int max)
{
    return v >= min && v <= max;
}

/* dx, dy within +-maks and not both 0 */
static int przesuniecie(const struct c1_zdarzenie *z, int maks)
{
    return w(z->dx, -maks, maks) && w(z->dy, -maks, maks) && (z->dx != 0 || z->dy != 0);
}

static int bez_przesuniecia(const struct c1_zdarzenie *z)
{
    return z->dx == 0 && z->dy == 0;
}

static int poprawne(const struct c1_zdarzenie *z)
{
    switch (z->typ) {
    case C1_ZD_KLAWISZ:
        return z->kod != 0 && z->kod <= C1_ZD_KOD_MAX && (z->kod < 0x100 || z->kod >= 0x160) && w(z->wartosc, 0, 2) &&
               bez_przesuniecia(z);
    case C1_ZD_RUCH:
        return z->wartosc == 0 && ((z->kod == 0 && przesuniecie(z, C1_ZD_RUCH_MAX)) ||
                                   (z->kod == C1_ZD_TOUCHPAD && przesuniecie(z, C1_ZD_RUCH_MAX * C1_ZD_CZESC)));
    case C1_ZD_PRZYCISK:
        return w(z->kod, 0x110, 0x117) && w(z->wartosc, 0, 1) && w(z->dx, 0, C1_ZD_STUKNIECIE) && z->dy == 0;
    case C1_ZD_PRZEWIJANIE:
        return w(z->kod, C1_ZD_KOLKO, C1_ZD_TOUCHPAD) && z->wartosc == 0 && przesuniecie(z, C1_ZD_PRZEWIN_MAX);
    case C1_ZD_PALCE: /* 0.30.0 */
        return z->kod == 0 && ((z->wartosc == 0 && przesuniecie(z, C1_ZD_ROZPED_MAX)) ||
                               (w(z->wartosc, 1, C1_ZD_PALCE_MAX) && bez_przesuniecia(z)));
    case C1_ZD_SZCZYPANIE:
        return w(z->kod, C1_ZD_SZCZYP_START, C1_ZD_SZCZYP_KONIEC) && w(z->wartosc, C1_ZD_SKALA_MIN, C1_ZD_SKALA_MAX) &&
               (z->kod != C1_ZD_SZCZYP_START || z->wartosc == C1_ZD_SKALA_JEDEN) && bez_przesuniecia(z);
    case C1_ZD_GEST:
        return w(z->kod, C1_ZD_GEST_GORA, C1_ZD_GEST_PRAWO) && z->wartosc == 0 && bez_przesuniecia(z);
    case C1_ZD_POLOZENIE: /* 0.30.2; dx, dy <= INT16_MAX as they are */
        return z->kod == 0 && z->wartosc == 0 && z->dx >= 0 && z->dy >= 0;
    default:
        return 0;
    }
}

int c1_zdarzenie_sprawdz(const void *buf, size_t len, struct c1_zdarzenie *out)
{
    struct c1_zdarzenie z;

    memset(out, 0, sizeof *out);
    if (buf == NULL || len != sizeof z)
        return -1;
    memcpy(&z, buf, sizeof z); /* no aliasing/alignment assumptions about buf */
    if (z.wersja != C1_ZDARZENIE_WERSJA || z.dlugosc != sizeof z || z.zarezerwowane != 0 || !poprawne(&z))
        return -1;
    *out = z;
    return 0;
}
