/* C1 — host test of the service protocol: the screen's brightness (0.23.0, ADR 0092) — the backlight from nadzorca
 * (PODSWIETLENIE, ekran's control channel, with its file) and the setting C1_UST_JASNOSC (Ustawienia and the shell →
 * ekran, ekran → everyone; 0 = no backlight, from ekran only); src/wspolne/c1_kom_ekran.c, c1_kom_nadzorca.c. Part of
 * test_komunikat (test_komunikat.h). */
#define C1_TEST_CZESC
#include "test_komunikat.h"

void jasnosc(void)
{
    static const int32_t dobre[] = { C1_JASNOSC_MIN, 10, 55, 100 }, zle_wartosci[] = { -1, 1, 4, 101, 255, 1000 };
    size_t i;
    /* the backlight: only from nadzorca on ekran's control channel, always with its file */
    EXPECT(ok(K(C1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(ok(K(C1_KOM_PODSWIETLENIE, 0, 1, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(ok(K(C1_KOM_PODSWIETLENIE, 0, C1_PODSW_MAKS, C1_PODSW_MAKS, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_PODSWIETLENIE, C1_KIER_STEROWANIE));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_PODSWIETLENIE, C1_KIER_DO_EKRANU));
    /* NEGATIVE: no levels, a level above the highest, too many levels, another field, another channel */
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 0, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, 256, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, -1, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, C1_PODSW_MAKS + 1, 5, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 1, 255, 128, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, 128, 1, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 1), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(zle(K(C1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), C1_KIER_OD_NADZORCY));
    /* the brightness: 5..100 % both ways */
    for (i = 0; i < sizeof dobre / sizeof dobre[0]; i++) {
        EXPECT(ok(K(C1_KOM_USTAW, 0, C1_UST_JASNOSC, dobre[i], 0, 0, 0), C1_KIER_DO_EKRANU));
        EXPECT(ok(K(C1_KOM_USTAWIENIE, 0, C1_UST_JASNOSC, dobre[i], 0, 0, 0), C1_KIER_OD_EKRANU));
    }
    for (i = 0; i < sizeof zle_wartosci / sizeof zle_wartosci[0]; i++) {
        EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_JASNOSC, zle_wartosci[i], 0, 0, 0), C1_KIER_DO_EKRANU));
        EXPECT(zle(K(C1_KOM_USTAWIENIE, 0, C1_UST_JASNOSC, zle_wartosci[i], 0, 0, 0), C1_KIER_OD_EKRANU));
    }
    /* 0 = no backlight: ekran says it, nobody sets it (a dark screen) */
    EXPECT(ok(K(C1_KOM_USTAWIENIE, 0, C1_UST_JASNOSC, 0, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_JASNOSC, 0, 0, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_JASNOSC, 50, 1, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(zle(K(C1_KOM_USTAW, 1, C1_UST_JASNOSC, 50, 0, 0, 0), C1_KIER_DO_EKRANU));
    /* the keys before it still mean what they meant */
    EXPECT(C1_UST_JASNOSC == C1_UST_SKALA_AUTO + 1 && C1_UST_ODSWIEZANIE == C1_UST_JASNOSC + 1);
    EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_MAKS + 1, 50, 0, 0, 0), C1_KIER_DO_EKRANU));
    /* 0.25.12: the refresh rate chosen — 0 the largest, else 10..1000 Hz, both ways */
    for (i = 0; i < 4; i++) {
        static const int32_t hz[] = { 0, C1_ODSW_MIN, 120, C1_HZ_MAKS }, zle_hz[] = { -1, 1, C1_ODSW_MIN - 1, C1_HZ_MAKS + 1 };
        EXPECT(ok(K(C1_KOM_USTAW, 0, C1_UST_ODSWIEZANIE, hz[i], 0, 0, 0), C1_KIER_DO_EKRANU));
        EXPECT(ok(K(C1_KOM_USTAWIENIE, 0, C1_UST_ODSWIEZANIE, hz[i], 0, 0, 0), C1_KIER_OD_EKRANU));
        EXPECT(zle(K(C1_KOM_USTAW, 0, C1_UST_ODSWIEZANIE, zle_hz[i], 0, 0, 0), C1_KIER_DO_EKRANU));
        EXPECT(zle(K(C1_KOM_USTAWIENIE, 0, C1_UST_ODSWIEZANIE, zle_hz[i], 0, 0, 0), C1_KIER_OD_EKRANU));
    }
    /* the rates to choose from: row 1..b of them, from ekran only */
    EXPECT(ok(K(C1_KOM_ODSWIEZANIE, 1, 144, 3, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(ok(K(C1_KOM_ODSWIEZANIE, 3, 60, 3, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(ok(K(C1_KOM_ODSWIEZANIE, C1_ODSW_MAKS, 24, C1_ODSW_MAKS, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 0, 60, 3, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 4, 60, 3, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, 60, 0, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, 60, C1_ODSW_MAKS + 1, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, C1_ODSW_MIN - 1, 1, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, C1_HZ_MAKS + 1, 1, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, 60, 1, 1, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(zle(K(C1_KOM_ODSWIEZANIE, 1, 60, 1, 0, 0, 0), C1_KIER_DO_EKRANU));
}
