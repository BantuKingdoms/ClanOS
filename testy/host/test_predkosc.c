/* Host test: the pointer's speed of the mouse and of the touchpad (src/ekran/predkosc.h, 0.30.1). */
#include "c1_test_host.h"
#include "predkosc.h"

int main(void)
{
    /* three steps, each one faster than the one before */
    EXPECT(predkosc_myszy(1) < predkosc_myszy(2) && predkosc_myszy(2) < predkosc_myszy(3));
    EXPECT(predkosc_gladzika(1) < predkosc_gladzika(2) && predkosc_gladzika(2) < predkosc_gladzika(3));
    EXPECT(predkosc_myszy(2) == 1.0f && predkosc_myszy(0) == 1.0f && predkosc_myszy(4) == 1.0f && predkosc_myszy(-1) == 1.0f);
    /* the switches of the same setting do not change the speed */
    for (int v = 1; v <= 3; v++)
        EXPECT(predkosc_gladzika(v | (C1_GLADZIK_MASKA & ~C1_GLADZIK_PREDKOSC)) == predkosc_gladzika(v));
    EXPECT(predkosc_gladzika(0) == predkosc_gladzika(C1_GLADZIK_DOMYSLNY));
    /* an update from before 0.30.0: a setting C1 takes, the choice of the mouse, everything switched on, no pad slower */
    for (int m = 1; m <= 3; m++) {
        int g = gladzik_jak_mysz(m);
        EXPECT(c1_ustawienie_poprawne(C1_UST_GLADZIK, g) && (g & C1_GLADZIK_PREDKOSC) == m && (g & ~C1_GLADZIK_PREDKOSC) == 0);
        EXPECT(predkosc_gladzika(g) > predkosc_myszy(m));
    }
    EXPECT(gladzik_jak_mysz(0) == C1_GLADZIK_DOMYSLNY && gladzik_jak_mysz(7) == C1_GLADZIK_DOMYSLNY);
    return C1_TEST_KONIEC("test_predkosc");
}
