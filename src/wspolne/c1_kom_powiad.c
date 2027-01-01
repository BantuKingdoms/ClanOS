/* C1 — checking the messages of a zone's notifications (0.32.0, ADR 0128): a zone's VMM ↔ nadzorca ↔ gui. The VMM speaks for
 * hostile pages: the numbers here, the text in the memfd (c1_powiad_czytaj) at nadzorca and once more at gui. */
#include "c1_kom_wew.h"
#include "c1_powiad.h"

static int numer(int32_t nr)
{
    return nr >= 1 && (uint32_t)nr <= C1_PS_NR_MAKS;
}

static int strefa(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_STREFY_MAKS;
}

static int dlugosc(int32_t n)
{
    return n == 0 || w(n, C1_POWIAD_MIN, C1_POWIAD_MAKS);
}

/* 1 for a valid message of this group, 0 for an invalid one and for a type of another group. */
int c1_kom_sprawdz_powiad(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_STREFA_POWIAD:
        return kier == C1_KIER_DO_NADZORCY && numer((int32_t)k->obiekt) && dlugosc(k->a) && zera(k, 1);
    case C1_KOM_POWIADOMIENIE:
        return kier == C1_KIER_OD_NADZORCY && strefa(k->obiekt) && numer(k->a) && dlugosc(k->b) && zera(k, 2);
    case C1_KOM_POWIADOMIENIE_ODP:
        return kier == C1_KIER_DO_NADZORCY && strefa(k->obiekt) && numer(k->a) && w(k->b, C1_POWIAD_ZAMKNIETE, C1_POWIAD_KLIK) &&
               zera(k, 2);
    case C1_KOM_STREFA_POWIAD_ODP:
        return kier == C1_KIER_OD_NADZORCY && numer((int32_t)k->obiekt) && w(k->a, C1_POWIAD_ZAMKNIETE, C1_POWIAD_KLIK) && zera(k, 1);
    default:
        return 0;
    }
}
