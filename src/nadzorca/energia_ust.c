/* C1 nadzorca — the chosen power plan and whether the second graphics card may sleep, kept in skarbiec (ADR 0096): object
 * C1_OB_ENERGIA of C1_WL_SYSTEM, "K1E1" (c1_energia.h). Its own object, not a new field of ekran's settings: a C1 that
 * does not know it leaves it alone (ADR 0090, no one-way doors). Without permanent data nothing is kept. */
#include "nadzorca.h"

#include "c1_energia.h"

#define C1_OB_ENERGIA 6

static int kanal = -1, wczytane, czyta;
static int zalegly_plan = -1, zalegly_gpu = -1; /* a choice not in skarbiec yet (-1: none) */

static void rozlacz(void)
{
    if (kanal >= 0)
        close(kanal);
    kanal = -1;
    czyta = 0;
}

static void zapisz_zalegly(void)
{
    uint8_t b[C1_ENERGIA_ZAPIS_BAJTY];
    if (kanal < 0 || czyta || zalegly_plan < 0)
        return;
    if (c1_energia_zapis_koduj(b, zalegly_plan, zalegly_gpu) == 0 &&
        c1_skarb_zapisz(kanal, C1_OB_ENERGIA, b, sizeof b) != 0)
        return; /* the channel is full: again on the next pass */
    zalegly_plan = zalegly_gpu = -1;
}

void energia_ust_zapisz(int plan, int gpu_sen)
{
    if (stan_skarbca != C1_SKARB_TRWALY)
        return;
    zalegly_plan = plan;
    zalegly_gpu = gpu_sen;
    zapisz_zalegly();
}

static void odbierz(void)
{
    for (int i = 0; i < 8 && kanal >= 0; i++) {
        struct c1_komunikat k;
        uint8_t b[C1_ENERGIA_ZAPIS_BAJTY];
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(kanal, C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC) {
            rozlacz();
            return;
        }
        if (w == C1_ODB_JEST && k.obiekt == C1_OB_ENERGIA && czyta && k.typ == C1_KOM_SKARB_DANE) {
            int plan = C1_PLAN_AUTO, gpu = C1_GPU_SEN_AUTO;
            czyta = 0;
            wczytane = 1;
            if (zalegly_plan < 0 && k.a == (int32_t)sizeof b && c1_memfd_czytaj(fd, b, sizeof b) == 0 &&
                c1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == 0)
                energia_wczytano(plan, gpu); /* unless the user has chosen again in the meantime */
        } else if (w == C1_ODB_JEST && k.typ == C1_KOM_SKARB_WYNIK && k.a == C1_KOM_SKARB_CZYTAJ && czyta) {
            czyta = 0; /* nothing kept yet */
            wczytane = 1;
        }
        if (fd >= 0)
            close(fd);
    }
}

void energia_ust_okresowe(void)
{
    if (stan_skarbca != C1_SKARB_TRWALY || skarbiec()->pid <= 0) {
        rozlacz();
        return;
    }
    if (kanal < 0) {
        struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_SKARB_CZYTAJ, C1_OB_ENERGIA, 0, 0, 0, 0, 0);
        kanal = kanal_do_skarbca(C1_WL_SYSTEM, 0);
        if (kanal < 0 || fcntl(kanal, F_SETFL, O_NONBLOCK) != 0 ||
            (!wczytane && c1_kanal_wyslij(kanal, &k, sizeof k, -1) != 0))
            rozlacz();
        else
            czyta = !wczytane;
    }
    odbierz();
    zapisz_zalegly();
}
