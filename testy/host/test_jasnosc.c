/* Host test of the screen's brightness rules (src/wspolne/c1_jasnosc.c, 0.23.0, ADR 0092): which backlight, the level
 * of a percent and back, the steps of the brightness keys. Checks behaviour, never the formulas. */
#include <stdint.h>

#include "c1_jasnosc.h"
#include "c1_komunikat.h"
#include "c1_test_host.h"

static void rodzaje(void)
{
    EXPECT(c1_podsw_rodzaj("firmware\n") == C1_PODSW_FIRMWARE);
    EXPECT(c1_podsw_rodzaj("platform") == C1_PODSW_PLATFORM);
    EXPECT(c1_podsw_rodzaj("raw\n") == C1_PODSW_RAW);
    EXPECT(c1_podsw_rodzaj("") == C1_PODSW_NIEZNANY);
    EXPECT(c1_podsw_rodzaj("rawx") == C1_PODSW_NIEZNANY);
    EXPECT(c1_podsw_rodzaj("ra") == C1_PODSW_NIEZNANY);
    EXPECT(c1_podsw_rodzaj("Firmware") == C1_PODSW_NIEZNANY);
}

static void wybor(void)
{
    /* the first known one is taken; an unknown one never */
    EXPECT(c1_podsw_lepszy(C1_PODSW_RAW, "intel_backlight", C1_PODSW_NIEZNANY, ""));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_NIEZNANY, "x", C1_PODSW_NIEZNANY, ""));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_NIEZNANY, "a", C1_PODSW_RAW, "b"));
    /* ThinkPad X230: acpi_video0 (firmware) before intel_backlight (raw), whichever comes first */
    EXPECT(c1_podsw_lepszy(C1_PODSW_FIRMWARE, "acpi_video0", C1_PODSW_RAW, "intel_backlight"));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_RAW, "intel_backlight", C1_PODSW_FIRMWARE, "acpi_video0"));
    /* a laptop's own driver (platform) before the card's (raw), after the firmware's */
    EXPECT(c1_podsw_lepszy(C1_PODSW_PLATFORM, "ideapad", C1_PODSW_RAW, "amdgpu_bl1"));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_PLATFORM, "ideapad", C1_PODSW_FIRMWARE, "acpi_video0"));
    /* the same kind: the smaller name, so every start picks the same one (Zephyrus G14: amdgpu_bl1 and amdgpu_bl2) */
    EXPECT(c1_podsw_lepszy(C1_PODSW_RAW, "amdgpu_bl1", C1_PODSW_RAW, "amdgpu_bl2"));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_RAW, "amdgpu_bl2", C1_PODSW_RAW, "amdgpu_bl1"));
    EXPECT(!c1_podsw_lepszy(C1_PODSW_RAW, "amdgpu_bl1", C1_PODSW_RAW, "amdgpu_bl1"));
}

static void poziomy(void)
{
    static const int32_t MAKSY[] = { 1, 7, 15, 100, 255, 937, 4882, 65535, 96000, C1_PODSW_MAKS };
    unsigned i;
    int32_t p;
    for (i = 0; i < sizeof MAKSY / sizeof MAKSY[0]; i++) {
        int32_t m = MAKSY[i], poprz = 0;
        EXPECT(c1_jasnosc_poziom(100, m) == m);         /* 100 %: the highest level */
        EXPECT(c1_jasnosc_poziom(C1_JASNOSC_MIN, m) >= 1); /* never a dark screen */
        for (p = C1_JASNOSC_MIN; p <= 100; p++) {
            int32_t poz = c1_jasnosc_poziom(p, m);
            EXPECT(poz >= 1 && poz <= m && poz >= poprz); /* in range, never down as the percent goes up */
            poprz = poz;
            if (m >= 100) /* enough levels: the percent comes back as it was */
                EXPECT(c1_jasnosc_procent(poz, m) == p);
        }
        EXPECT(c1_jasnosc_procent(0, m) == C1_JASNOSC_MIN); /* the firmware left it dark: shown as the lowest */
        EXPECT(c1_jasnosc_procent(m, m) == 100);
    }
    /* out of range comes back in range */
    EXPECT(c1_jasnosc_poziom(0, 255) == c1_jasnosc_poziom(C1_JASNOSC_MIN, 255));
    EXPECT(c1_jasnosc_poziom(250, 255) == 255);
    EXPECT(c1_jasnosc_procent(9999, 255) == 100);
    EXPECT(c1_jasnosc_procent(-5, 255) == C1_JASNOSC_MIN);
    EXPECT(c1_jasnosc_poziom(50, 0) == 1);
    EXPECT(c1_jasnosc_poziom(50, 255) == 128);
}

static void kroki(void)
{
    int32_t p;
    EXPECT(c1_jasnosc_krok(50, 1) == 60);
    EXPECT(c1_jasnosc_krok(50, 0) == 40);
    EXPECT(c1_jasnosc_krok(55, 1) == 60); /* from between the steps: to the next one, not by 10 */
    EXPECT(c1_jasnosc_krok(55, 0) == 50);
    EXPECT(c1_jasnosc_krok(100, 1) == 100);
    EXPECT(c1_jasnosc_krok(10, 0) == C1_JASNOSC_MIN);
    EXPECT(c1_jasnosc_krok(C1_JASNOSC_MIN, 0) == C1_JASNOSC_MIN);
    EXPECT(c1_jasnosc_krok(C1_JASNOSC_MIN, 1) == 10);
    for (p = C1_JASNOSC_MIN; p <= 100; p++) { /* every key press moves, unless at the end; at most 10 */
        int32_t g = c1_jasnosc_krok(p, 1), d = c1_jasnosc_krok(p, 0);
        EXPECT(p == 100 ? g == 100 : g > p && g - p <= 10);
        EXPECT(p == C1_JASNOSC_MIN ? d == p : d < p && p - d <= 10);
        EXPECT(g % 10 == 0 && (d % 10 == 0 || d == C1_JASNOSC_MIN));
    }
}

int main(void)
{
    rodzaje();
    wybor();
    poziomy();
    kroki();
    return C1_TEST_KONIEC("test_jasnosc");
}
