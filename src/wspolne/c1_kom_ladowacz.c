/* C1 — checking the messages of the kernel module loader (0.33.0, ADR 0134): nadzorca ↔ ladowacz.
 * One of the groups of c1_komunikat_sprawdz (c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_moduly.h"

int c1_kom_sprawdz_ladowacz(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_LAD_ZAMONTUJ:
        return kier == C1_KIER_DO_LADOWACZA && k->obiekt == 0 && w(k->a, 0, C1_LAD_DM_MAKS) && zera(k, 1);
    case C1_KOM_LAD_ALIAS:
        return kier == C1_KIER_DO_LADOWACZA && k->obiekt == 0 && w(k->a, 1, (int32_t)C1_LAD_PACZKA_MAKS) && zera(k, 1);
    case C1_KOM_LAD_MODUL:
        if (kier != C1_KIER_DO_LADOWACZA || k->obiekt != 0 || !zera(k, 2))
            return 0;
        if (k->a == C1_LAD_TEST_HWSIM)
            return w(k->b, 1, C1_LAD_HWSIM_MAKS);
        return k->a == C1_LAD_TEST_VHCI && k->b == 0;
    case C1_KOM_LAD_WYNIK:
        return kier == C1_KIER_OD_LADOWACZA && k->obiekt == 0 && (k->a == 0 || k->a == -1) &&
               w(k->b, 0, (int32_t)C1_MOD_MAKS) && w(k->c, 0, (int32_t)C1_MOD_MAKS) &&
               w(k->d, 0, (int32_t)C1_MOD_MAKS) && k->e == 0;
    default:
        return 0;
    }
}
