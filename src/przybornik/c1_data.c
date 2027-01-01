#include "c1_data.h"

#include <stdio.h>

#include "c1_czas.h"
#include "c1_jezyk.h"

void c1_data_tekst(int64_t utc, char *buf, size_t n)
{
    struct c1_data d;
    c1_czas_lokalny(utc, &d);
    if (c1_jezyk() == C1_JEZYK_POLSKI)
        snprintf(buf, n, "%02d.%02d.%04d %02d:%02d", d.dzien, d.miesiac, d.rok, d.godzina, d.minuta);
    else
        snprintf(buf, n, "%d %s %d, %02d:%02d", d.dzien, c1_t(c1_miesiac_skrot(d.miesiac)), d.rok, d.godzina, d.minuta);
}
