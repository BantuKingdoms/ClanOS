/* C1 — checking the messages of sleep (0.29.0, ADR 0109): nadzorca ↔ ekran, skarbiec → nadzorca, nadzorca → gui,
 * Ustawienia and the zones' VMMs. One of the groups of c1_komunikat_sprawdz (c1_kom_wew.h). */
#include "c1_kom_wew.h"

/* SEN_STAN: the numbers belong to a sleep that worked, and to nothing else. */
static int stan(const struct c1_komunikat *k)
{
    if (!w(k->a, 0, 1) || !w(k->b, C1_SEN_NIE_BYLO, C1_SEN_NIEUDANE))
        return 0;
    if (k->b != C1_SEN_UDANE)
        return zera(k, 2);
    return w(k->c, 0, C1_SEN_MAKS_S) && w(k->d, -1, 1000) && w(k->e, -1, 100);
}

int c1_kom_sprawdz_sen(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    switch (k->typ) {
    case C1_KOM_SEN:
        return kier == C1_KIER_STEROWANIE && w(k->a, 0, 1) && w(k->b, 0, k->a ? 0 : 1) && zera(k, 2);
    case C1_KOM_SEN_EKRAN:
        return kier == C1_KIER_DO_NADZORCY && w(k->a, C1_SEN_EKRAN_ZGASZONY, C1_SEN_EKRAN_DOTYK) && zera(k, 1);
    case C1_KOM_BLOKADA:
        return ((kier == C1_KIER_STEROWANIE && w(k->a, 0, 1)) || (kier == C1_KIER_DO_NADZORCY && k->a == 0)) && zera(k, 1);
    case C1_KOM_SEN_STAN:
        return kier == C1_KIER_OD_NADZORCY && stan(k);
    case C1_KOM_SKARB_KLUCZ:
        return ((kier == C1_KIER_STEROWANIE && k->a == 1) || (kier == C1_KIER_DO_NADZORCY && w(k->a, 0, 1))) && zera(k, 1);
    case C1_KOM_STREFA_KLUCZ:
        return kier == C1_KIER_OD_NADZORCY && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_STREFA_POBUDKA:
        return kier == C1_KIER_OD_NADZORCY && w(k->a, 1, C1_SEN_MAKS_S) && zera(k, 1);
    default:
        return 0;
    }
}
