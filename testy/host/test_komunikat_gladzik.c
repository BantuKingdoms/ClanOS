/* C1 — host test of the service protocol: the touchpad (0.30.0, ADR 0115; test_komunikat.h) — its setting, a pinch over
 * a window, three fingers for the shell. */
#define C1_TEST_CZESC
#include "test_komunikat.h"

void gladzik(void)
{
    /* 0.30.0: gładzik — szybkość 1..3, cztery wyłączniki */
    EXPECT(ok(K(C1_KOM_USTAW, 0, C1_UST_GLADZIK, C1_GLADZIK_DOMYSLNY, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           ok(K(C1_KOM_USTAW, 0, C1_UST_GLADZIK, C1_GLADZIK_MASKA, 0, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_GLADZIK, C1_GLADZIK_BEZ_GESTOW, 0, 0, 0), C1_KIER_DO_EKRANU)); /* bez szybkości */
    EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_GLADZIK, C1_GLADZIK_MASKA + 1, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           zle(K(C1_KOM_USTAW, 0, C1_UST_GLADZIK, 0, 0, 0, 0), C1_KIER_DO_EKRANU));
    /* 0.30.0 (ADR 0115): szczypanie nad oknem, gest trzema palcami dla pulpitu */
    EXPECT(ok(K(C1_KOM_SZCZYPANIE, 1, 40, -3, C1_SZCZYP_START, C1_SZCZYP_JEDEN, 0), C1_KIER_OD_EKRANU) &&
           ok(K(C1_KOM_SZCZYPANIE, 1, 40, 3, C1_SZCZYP_ZMIANA, C1_SZCZYP_MAKS, 0), C1_KIER_OD_EKRANU) &&
           ok(K(C1_KOM_SZCZYPANIE, 1, 40, 3, C1_SZCZYP_KONIEC, C1_SZCZYP_MIN, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, C1_SZCZYP_START, 1200, 0), C1_KIER_OD_EKRANU)); /* początek = 1 */
    EXPECT(zle(K(C1_KOM_SZCZYPANIE, 0, 0, 0, C1_SZCZYP_ZMIANA, 1200, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, 0, 1200, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, 4, 1200, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, C1_SZCZYP_ZMIANA, C1_SZCZYP_MIN - 1, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, C1_SZCZYP_ZMIANA, C1_SZCZYP_MAKS + 1, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, C1_SZCZYP_ZMIANA, 1200, 1), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_SZCZYPANIE, 1, 0, 0, C1_SZCZYP_ZMIANA, 1200, 0), C1_KIER_DO_EKRANU)); /* klient nie wysyła */
    EXPECT(ok(K(C1_KOM_GEST, 0, C1_GEST_GORA, 0, 0, 0, 0), C1_KIER_OD_EKRANU) &&
           ok(K(C1_KOM_GEST, 0, C1_GEST_PRAWO, 0, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_GEST, 0, 0, 0, 0, 0, 0), C1_KIER_OD_EKRANU) && zle(K(C1_KOM_GEST, 0, 5, 0, 0, 0, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_GEST, 1, 1, 0, 0, 0, 0), C1_KIER_OD_EKRANU) && zle(K(C1_KOM_GEST, 0, 1, 1, 0, 0, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_GEST, 0, 1, 0, 0, 0, 0), C1_KIER_DO_EKRANU));
}
