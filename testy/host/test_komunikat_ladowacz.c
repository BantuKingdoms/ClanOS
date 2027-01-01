/* C1 — host test of the service protocol: kernel module loader channel (0.33.0, ADR 0134; test_komunikat.h). */
#define C1_TEST_CZESC
#include "c1_moduly.h"
#include "test_komunikat.h"

void ladowacz(void)
{
    const enum c1_kanal_kierunek d = C1_KIER_DO_LADOWACZA, o = C1_KIER_OD_LADOWACZA;

    /* C1_KOM_LAD_ZAMONTUJ: dm minor 0..C1_LAD_DM_MAKS, carries block fd */
    EXPECT(ok(K(C1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_LAD_ZAMONTUJ, 0, C1_LAD_DM_MAKS, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 0, -1, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 0, C1_LAD_DM_MAKS + 1, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 1, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 0, 0, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));

    /* C1_KOM_LAD_ALIAS: byte size 1..C1_LAD_PACZKA_MAKS, carries sealed memfd */
    EXPECT(ok(K(C1_KOM_LAD_ALIAS, 0, 1, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_LAD_ALIAS, 0, (int32_t)C1_LAD_PACZKA_MAKS, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 0, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 0, (int32_t)C1_LAD_PACZKA_MAKS + 1, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 0, -1, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 1, 10, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 0, 10, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_ALIAS, 0, 10, 0, 0, 0, 0), o));

    /* C1_KOM_LAD_MODUL: test-only virtual modules */
    EXPECT(ok(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_HWSIM, 1, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_HWSIM, C1_LAD_HWSIM_MAKS, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_VHCI, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_HWSIM, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_HWSIM, C1_LAD_HWSIM_MAKS + 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_VHCI, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, 3, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_VHCI, 0, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_LAD_MODUL, 0, C1_LAD_TEST_VHCI, 0, 0, 0, 0), o));

    /* C1_KOM_LAD_WYNIK: status 0/-1, counts 0..C1_MOD_MAKS */
    EXPECT(ok(K(C1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_LAD_WYNIK, 0, -1, 5, 2, (int32_t)C1_MOD_MAKS, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 1, 0, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, -2, 0, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, -1, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, (int32_t)C1_MOD_MAKS + 1, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, 0, -1, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, 0, 0, (int32_t)C1_MOD_MAKS + 1, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 1), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 1, 0, 0, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 0), d));

    /* descriptors: only ZAMONTUJ and ALIAS carry one */
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_LAD_ZAMONTUJ, d));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_LAD_ALIAS, d));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_LAD_MODUL, d));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_LAD_WYNIK, o));
}
