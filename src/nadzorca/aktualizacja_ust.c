/* C1 nadzorca — "Sprawdzaj sam" (0.10.5 step 2b, D4) and the update branch (0.22.0 step 4, ADR 0090, D2) kept in
 * skarbiec: owner C1_WL_SYSTEM, object C1_OB_AKTUALIZACJE, little endian:
 *   "K1S1" (up to 0.21.x): 8 bytes — 1 (on) or 0 (off); read as the Main branch (every C1 that wrote it was Main's)
 *   "K1S2" (from 0.22.0): 12 bytes — "Sprawdzaj sam" 1/0, the branch 0 Główna / 1 Beta (C1_GALAZ_*)
 * Until it is read nadzorca does not check by itself (a C1 the owner told not to must not look while it starts); the vault
 * in memory (no C1-DANE) or nothing saved: on, and the branch this C1 was built for (D2: a C1 from a Beta image listens
 * to the Beta from the start). A malformed object: the same defaults. C1 up to 0.21.x reads "K1S2" as malformed — on,
 * its own branch (Main): nothing it cannot live with (ADR 0090 Z1). Part of nadzorca (aktualizacja.c asks; see main.c). */
#include "nadzorca.h"

#include "c1_bytes.h"
#include "c1_wydania.h"

#define C1_OB_AKTUALIZACJE 5 /* nadzorca (C1_WL_SYSTEM): "Sprawdzaj sam" and update branch — beside C1_OB_STREFY */

static int kanal = -1, wczytane, czyta;

static void rozlacz(void)
{
    if (kanal >= 0)
        close(kanal);
    kanal = -1;
    czyta = 0;
}

int akt_ustawienie_wczytane(void)
{
    return wczytane || stan_skarbca != C1_SKARB_TRWALY;
}

void akt_zapisz_ustawienie(int wlaczone, int galaz)
{
    uint8_t b[12];
    memcpy(b, "K1S2", 4);
    c1_write32(b + 4, wlaczone ? 1u : 0u);
    c1_write32(b + 8, galaz == C1_GALAZ_BETA ? 1u : 0u);
    if (kanal < 0 || c1_skarb_zapisz(kanal, C1_OB_AKTUALIZACJE, b, sizeof b) != 0)
        c1_log(TAG, "aktualizacja: ustawienie aktualizacji — zapis w skarbcu niemożliwy teraz");
}

/* The saved object (`n` bytes): "Sprawdzaj sam" and the branch, or the defaults (malformed). */
static void wczytaj(const uint8_t *b, int32_t n)
{
    if (n == 8 && memcmp(b, "K1S1", 4) == 0 && c1_read32(b + 4) <= 1)
        akt_ustawienie((int)c1_read32(b + 4), C1_GALAZ_GLOWNA);
    else if (n == 12 && memcmp(b, "K1S2", 4) == 0 && c1_read32(b + 4) <= 1 && c1_read32(b + 8) <= 1)
        akt_ustawienie((int)c1_read32(b + 4), (int)c1_read32(b + 8));
    else
        akt_ustawienie(1, C1_GALAZ_BUDOWY);
}

static void odbierz(void)
{
    for (int i = 0; i < 8 && kanal >= 0; i++) {
        struct c1_komunikat k;
        uint8_t b[12];
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(kanal, C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC) {
            rozlacz();
            return;
        }
        if (w == C1_ODB_JEST && k.obiekt == C1_OB_AKTUALIZACJE && czyta && k.typ == C1_KOM_SKARB_DANE) {
            int dobre = (k.a == 8 || k.a == 12) && c1_memfd_czytaj(fd, b, (size_t)k.a) == 0;
            czyta = 0;
            wczytane = 1;
            wczytaj(b, dobre ? k.a : 0);
        } else if (w == C1_ODB_JEST && k.typ == C1_KOM_SKARB_WYNIK && k.a == C1_KOM_SKARB_CZYTAJ && czyta) {
            czyta = 0;
            wczytane = 1; /* nothing saved: on, the build's branch (aktualizacja.c starts with them) */
        }
        if (fd >= 0)
            close(fd);
    }
}

void akt_ustawienie_okresowe(void)
{
    if (stan_skarbca != C1_SKARB_TRWALY || skarbiec()->pid <= 0) {
        if (kanal >= 0)
            rozlacz();
    } else if (kanal < 0) {
        struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_SKARB_CZYTAJ, C1_OB_AKTUALIZACJE, 0, 0, 0, 0, 0);
        kanal = kanal_do_skarbca(C1_WL_SYSTEM, 0);
        if (kanal < 0 || fcntl(kanal, F_SETFL, O_NONBLOCK) != 0 || c1_kanal_wyslij(kanal, &k, sizeof k, -1) != 0)
            rozlacz();
        else
            czyta = !wczytane;
    }
    odbierz();
}
