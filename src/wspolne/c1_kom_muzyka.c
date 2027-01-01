/* C1 — checking the messages of music (0.17.5, ADR 0084): Muzyka ↔ nadzorca (a music decoder), Muzyka ↔ the music
 * decoder. One of the groups of c1_komunikat_sprawdz (c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_dzwiek.h"

/* OPIS reads the first piece skarbiec gives: one DOK_CZYTAJ, unless the decoder asked for more */
_Static_assert(C1_MUZ_OPIS_BAJTY == C1_DOK_KAWALEK, "OPIS: one piece");

static int typ_muzyki(int32_t t)
{
    return t >= 1 && t <= C1_TYPY_MAKS && c1_typ_rodzina(t) == C1_RODZINA_MUZYKA;
}

int c1_kom_sprawdz_muzyka(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_MUZYKA_DEKODER:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_MUZYKA_KANAL:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_DEKM_UTWOR:
        return kier == C1_KIER_DO_DEKODERA_MUZYKI && w(k->b, 1, C1_MUZ_TRYB_MAKS) &&
               w(k->a, 1, (int32_t)(k->b == C1_MUZ_TRYB_OPIS ? C1_MUZ_OPIS_KAWALKI * C1_DOK_KAWALEK : C1_MUZ_MAKS_BAJTY)) &&
               typ_muzyki(k->c) && w(k->d, k->a, (int32_t)C1_MUZ_MAKS_BAJTY) &&
               (k->b == C1_MUZ_TRYB_OPIS || k->d == k->a) && zera(k, 4);
    case C1_KOM_DEKM_KAWALEK:
        return kier == C1_KIER_DO_DEKODERA_MUZYKI && w(k->a, 0, (int32_t)(C1_MUZ_MAKS_BAJTY / C1_DOK_KAWALEK) - 1) &&
               w(k->b, 1, (int32_t)C1_DOK_KAWALEK) && zera(k, 2);
    case C1_KOM_DEKM_OPIS:
        return kier == C1_KIER_OD_DEKODERA_MUZYKI && k->a == C1_MUZ_OPIS_REKORD &&
               (k->b == 0 || w(k->b, 2, C1_MUZ_OPIS_KAWALKI)) && zera(k, 2);
    case C1_KOM_DEKM_PROBKI:
        return kier == C1_KIER_OD_DEKODERA_MUZYKI && w(k->a, 1, (int32_t)C1_MUZ_CZESC_RAMEK) &&
               w(k->b, 0, (int32_t)C1_MUZ_CZESCI_MAKS - 1) && w(k->c, 0, 1) && c1_dzw_czestotliwosc(k->d) &&
               k->e == 0;
    case C1_KOM_DEKM_BLAD:
        return kier == C1_KIER_OD_DEKODERA_MUZYKI && w(k->a, C1_MUZ_BLAD_MIN, C1_MUZ_BLAD_FORMAT) && zera(k, 1);
    default:
        return 0;
    }
}
