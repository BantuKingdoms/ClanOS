/* C1 — checking the messages of the zone's connector (0.31.0, ADR 0124): the VMM ↔ lacznik. One of the groups of
 * c1_komunikat_sprawdz (c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_lacznik.h"
#include "c1_siec.h"

static int polaczenie(const struct c1_komunikat *k)
{
    return k->obiekt >= 1 && k->obiekt <= C1_STREFA_POLACZENIA_MAKS && k->a >= 1;
}

static int odpowiedz(const struct c1_komunikat *k)
{
    int zuzyte = w(k->c, 1, C1_LACZNIK_BAJTY);
    if (!polaczenie(k))
        return 0;
    switch (k->b) {
    case C1_LACZ_WIECEJ:
    case C1_LACZ_ZLE_POWITANIE:
    case C1_LACZ_POZA_LISTA:
        return zera(k, 2);
    case C1_LACZ_POWITANIE:
    case C1_LACZ_POBRANE:
        return zuzyte && zera(k, 3);
    case C1_LACZ_ADRES:
    case C1_LACZ_NAZWA:
        return zuzyte && c1_siec_serwer_dobry((uint32_t)k->d) && w(k->e, 1, 65535);
    case C1_LACZ_ODMOWA:
        return k->c == 0 && k->d == 0 && w(k->e, 1, 8);
    default:
        return 0;
    }
}

int c1_kom_sprawdz_lacznik(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_LACZNIK_OKNO:
    case C1_KOM_LACZNIK_DNS:
    case C1_KOM_LACZNIK_BEZ_DNS:
        return kier == C1_KIER_DO_LACZNIKA && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_LACZNIK_BAJTY:
        return kier == C1_KIER_DO_LACZNIKA && polaczenie(k) && w(k->b, 1, C1_LACZNIK_BAJTY) &&
               w(k->c, C1_LACZ_ETAP_POWITANIE, C1_LACZ_ETAP_PROSBA) && zera(k, 3);
    case C1_KOM_LACZNIK_ODP:
        return kier == C1_KIER_OD_LACZNIKA && odpowiedz(k);
    case C1_KOM_LACZNIK_POTRZEBA:
        return kier == C1_KIER_OD_LACZNIKA && k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    default:
        return 0;
    }
}
