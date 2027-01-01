/* C1 — host test of the messages about files between the zones and Pliki: VMM ↔ nadzorca, nadzorca ↔ gui (0.11.0,
 * ADR 0052; c1_kom_pobrane.c), the button "Pliki" of a zone's window: ekran ↔ gui (0.28.5, ADR 0104; c1_kom_ekran.c) and
 * a file picked for a zone: gui ↔ skarbiec (c1_kom_skarb.c). Part of test_komunikat (test_komunikat.h). */
#define C1_TEST_CZESC
#include "test_komunikat.h"

/* POBRANIE_WYNIK: a saved file says where it is, its number and its type (0.28.5); any other end says nothing more. */
static void wynik(void)
{
    const int32_t id = (int32_t)C1_DOK_PIERWSZY, o = C1_KIER_OD_NADZORCY;
    EXPECT(ok(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_MIEJSCE, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, -1, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_MAKS + 1, 0, 0, 0), o));
    for (int gdzie = C1_POB_GDZIE_POBRANE; gdzie <= C1_POB_GDZIE_WYBRANE; gdzie++)
        EXPECT(ok(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, gdzie, id, C1_TYP_INNY), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, C1_POB_GDZIE_NIGDZIE, id, C1_TYP_INNY), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, C1_POB_GDZIE_WYBRANE + 1, id, C1_TYP_INNY), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, C1_POB_GDZIE_POBRANE, id - 1, C1_TYP_INNY), o)); /* a folder */
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, C1_POB_GDZIE_POBRANE, id, 0), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_ZAPISANY, C1_POB_GDZIE_POBRANE, id, C1_TYPY_MAKS + 1), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_BLAD, C1_POB_GDZIE_POBRANE, id, C1_TYP_INNY), o));
    EXPECT(zle(K(C1_KOM_POBRANIE_WYNIK, 2, 5, C1_PS_W_BLAD, 0, 0, 0), C1_KIER_DO_NADZORCY));
}

/* 0.11.0 step 2 (ADR 0052): a file from a zone into Pliki — VMM ↔ nadzorca, nadzorca ↔ gui (c1_kom_pobrane.c). */
void pobrane(void)
{
    const int32_t kaw = (int32_t)C1_DOK_KAWALEK, d = C1_KIER_DO_NADZORCY, o = C1_KIER_OD_NADZORCY;
    EXPECT(ok(K(C1_KOM_STREFA_PLIK, 1, 2101473, 0, 17, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_PLIK, 7, 0, 256, 127, 0, 0), d)); /* 1 TiB: told, too big for Pliki */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 7, 1, 256, 127, 0, 0), d)); /* over C1_PS_ROZMIAR_MAKS */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 0, 10, 0, 5, 0, 0), d));    /* number 0 */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 1, 10, 0, 0, 0, 0), d));    /* no name */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 1, 10, 0, C1_DOK_NAZWA, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 1), d));    /* reserved */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 0), o));    /* from the VMM only */
    EXPECT(ok(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, kaw, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 0, 0, 0), d)); /* a short piece that is not the last */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, 0, 2, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, kaw + 1, 2, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_KAWALEK, 1, 5, (int32_t)C1_DOK_KAWALKI_MAKS, 1, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_PLIK_KONIEC, 3, C1_PS_W_BLAD, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_KONIEC, 3, C1_PS_W_ZAPISANY, 0, 0, 0, 0), d)); /* the VMM never says "saved" */
    EXPECT(ok(K(C1_KOM_STREFA_PLIK_ODP, 3, C1_PLIK_WYSLIJ, 0, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_STREFA_PLIK_ODP, 3, C1_PLIK_GOTOWE, C1_PS_W_ODMOWA, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_ODP, 3, C1_PLIK_DALEJ, 1, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_ODP, 3, C1_PLIK_GOTOWE, C1_PS_W_MAKS + 1, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_ODP, 3, 4, 0, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_PLIK_ODP, 3, C1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_POBRANIE, C1_STREFA_OGOLNA, 2, 300, 0, 13, C1_POB_ROD_PYTAJ), o));
    EXPECT(ok(K(C1_KOM_POBRANIE, 2, 2, 300, 0, 13, C1_POB_ROD_OD_RAZU), o)); /* 0.28.5: at once, after a gesture */
    EXPECT(ok(K(C1_KOM_POBRANIE, 2, 2, 300, 0, 13, C1_POB_ROD_ZMIANA), o));  /* a changed version of C1's file */
    EXPECT(zle(K(C1_KOM_POBRANIE, 2, 2, 300, 0, 13, C1_POB_ROD_ZMIANA + 1), o));
    EXPECT(zle(K(C1_KOM_POBRANIE, 2, 2, 300, 0, 13, -1), o));
    EXPECT(zle(K(C1_KOM_POBRANIE, 0, 2, 300, 0, 13, 0), o)); /* no zone */
    EXPECT(zle(K(C1_KOM_POBRANIE, C1_STREFY_MAKS + 1, 2, 300, 0, 13, 0), o));
    EXPECT(zle(K(C1_KOM_POBRANIE, 2, 0, 300, 0, 13, 0), o));
    EXPECT(ok(K(C1_KOM_POBRANIE_DECYZJA, 2, 5, C1_POB_ZAPISZ, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_POBRANIE_DECYZJA, 2, 5, C1_POB_ZOSTAW, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_POBRANIE_DECYZJA, 2, 5, C1_POB_ZAPISZ + 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_POBRANIE_DECYZJA, 2, 5, C1_POB_ZAPISZ, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_POBRANIE_DECYZJA, 2, 5, C1_POB_ZAPISZ, 0, 0, 0), o));
    wynik();
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_STREFA_PLIK, C1_KIER_DO_NADZORCY) &&
           c1_komunikat_z_deskryptorem(C1_KOM_STREFA_PLIK_KAWALEK, C1_KIER_DO_NADZORCY) &&
           c1_komunikat_z_deskryptorem(C1_KOM_POBRANIE, C1_KIER_OD_NADZORCY) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_STREFA_PLIK_ODP, C1_KIER_OD_NADZORCY));
    /* 0.11.0 step 3: a file to a zone and its changed version back */
    EXPECT(ok(K(C1_KOM_STREFA_PLIK, 1, 777, 0, 5, 3, 0), d));         /* d = C1's number of a file it sent */
    EXPECT(zle(K(C1_KOM_STREFA_PLIK, 1, 777, 0, 5, -1, 0), d));
    EXPECT(ok(K(C1_KOM_DOK_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_OGOLNA, 1, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(zle(K(C1_KOM_DOK_DO_STREFY, C1_FOLDER_POBRANE, C1_STREFA_OGOLNA, 0, 0, 0, 0), C1_KIER_DO_SKARBCA)); /* a folder */
    EXPECT(zle(K(C1_KOM_DOK_DO_STREFY, C1_DOK_PIERWSZY, 0, 0, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(ok(K(C1_KOM_DOK_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_OGOLNA, C1_PS_TRYB_UPUSC, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(zle(K(C1_KOM_DOK_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_OGOLNA, C1_PS_TRYB_MAKS + 1, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(ok(K(C1_KOM_SKARB_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_BANK, C1_PS_TRYB_UPUSC, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_SKARB_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_BANK, C1_PS_TRYB_ZAPISZ, 0, 0, 0), d)); /* 0.28.5 */
    EXPECT(zle(K(C1_KOM_SKARB_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_BANK, C1_PS_TRYB_ZAPISZ + 1, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_SKARB_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_BANK, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_SKARB_DO_STREFY, C1_DOK_PIERWSZY, C1_STREFA_BANK, 0, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(ok(K(C1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, 1, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_DO_PLIK, 4, 0, 2, 9, 1, 0), o));        /* over 4 GiB */
    EXPECT(ok(K(C1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, C1_PS_TRYB_UPUSC, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, C1_PS_TRYB_MAKS + 1, 0), o));
    EXPECT(ok(K(C1_KOM_STREFA_DO_KAWALEK, 4, kaw, 3, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_DO_KAWALEK, 4, 0, 3, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_STREFA_DO_ODP, 4, C1_PLIK_DALEJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_DO_ODP, 4, C1_PLIK_GOTOWE, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_DO_ODP, 4, C1_PLIK_GOTOWE, 2, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_DO_ODP, 4, C1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_STREFA_DO_PLIK, C1_KIER_OD_NADZORCY) &&
           c1_komunikat_z_deskryptorem(C1_KOM_SKARB_DO_STREFY, C1_KIER_DO_NADZORCY) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DOK_DO_STREFY, C1_KIER_DO_SKARBCA) && c1_kom_dok_prosba(C1_KOM_DOK_DO_STREFY));
    /* DOK_NOWY: the origin of a zone (C1_POCH_STREFA_OD + its number) for a file — no other number past C1's own */
    EXPECT(ok(K(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 100, C1_POCH_STREFA_OD + 2, 0), C1_KIER_DO_SKARBCA));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 100, C1_POCH_STREFA_OD, 0), C1_KIER_DO_SKARBCA));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 100, C1_POCH_STREFA_OD + C1_STREFY_MAKS + 1, 0),
               C1_KIER_DO_SKARBCA));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_FOLDER, 8, 0, C1_POCH_STREFA_OD + 2, 0), C1_KIER_DO_SKARBCA));
    EXPECT(strcmp(c1_poch_nazwa(C1_POCH_STREFA_OD + C1_STREFA_OGOLNA), "z przeglądarki · Ogólna") == 0 &&
           strcmp(c1_poch_nazwa(C1_POCH_STREFA_OD + C1_STREFA_PROBNA), "ze strefy próbnej") == 0 &&
           c1_poch_dobre(C1_POCH_STREFA_OD + 1) && !c1_poch_dobre(C1_POCH_MAKS + 1) && !c1_poch_dobre(0));
}

/* The button "Pliki" in the middle of a zone window's bar (0.28.5): its click, its state, the user's last gesture there. */
static void przycisk(void)
{
    const int32_t od = C1_KIER_OD_EKRANU, d = C1_KIER_DO_EKRANU, pelno = C1_PS_CZEKA + C1_PS_ZOSTAWIONYCH;
    EXPECT(ok(K(C1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 0, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_KLIK, 0, 0, 960, 40, 0, 0), od)); /* no zone */
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_KLIK, 0, C1_STREFY_MAKS + 1, 960, 40, 0, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_KLIK, 0, 2, C1_POZ_MAKS + 1, 40, 0, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 1, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 0, 0), d)); /* nobody else clicks it */
    EXPECT(ok(K(C1_KOM_STREFA_PLIKI_STAN, 0, 2, pelno, 1, 1, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_STAN, 0, 2, pelno + 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 2, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 0, 2, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 0, 0, 1), d));
    EXPECT(zle(K(C1_KOM_STREFA_PLIKI_STAN, 1, 2, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_GEST, 0, 2, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_GEST, 0, 2, 5, 0, 0, 0), d)); /* the shell asks, it does not tell */
    EXPECT(ok(K(C1_KOM_STREFA_GEST, 0, 2, -1, 0, 0, 0), od));
    EXPECT(ok(K(C1_KOM_STREFA_GEST, 0, 2, C1_GEST_MAKS_S, 1, 0, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_GEST, 0, 2, C1_GEST_MAKS_S + 1, 0, 0, 0), od));
    EXPECT(zle(K(C1_KOM_STREFA_GEST, 0, 2, 0, 2, 0, 0), od));
    EXPECT(ok(K(C1_KOM_STREFA_UPUSC, 0, 7, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_UPUSC, 0, 7, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_UPUSC, 0, 7, 0, 0, 0, 0), od));
}

/* "Dodaj plik z Plików…": the file picker for a zone (0.28.5). */
static void wybor_dla_strefy(void)
{
    const int32_t d = C1_KIER_DO_SKARBCA, od = C1_KIER_OD_SKARBCA;
    EXPECT(ok(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, C1_STREFA_OGOLNA, 0, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, C1_STREFY_MAKS + 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, -1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 1, 0), d)); /* a name to save under: only for a zone, of any type */
    EXPECT(ok(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, C1_STREFA_OGOLNA, C1_DOK_NAZWA - 1, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, C1_STREFA_OGOLNA, C1_DOK_NAZWA, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_PDF, 0, C1_STREFA_OGOLNA, 5, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, C1_STREFA_OGOLNA, 5, 1), d));
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, 0, 0, 0, C1_STREFA_OGOLNA, 5), od));
    EXPECT(zle(K(C1_KOM_DOK_PROSBA, 0, C1_APL_NOTATKI, 0, 0, 0, 5), od)); /* an application saves by itself */
    EXPECT(ok(K(C1_KOM_DOK_WYBRANO, C1_FOLDER_DOKUMENTY, 5, 0, 0, 0, 0), d) && ok(K(C1_KOM_DOK_WYBRANO, 100, 5, 1, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_DOK_WYBRANO, 0, 5, 0, 0, 0, 0), d) && zle(K(C1_KOM_DOK_WYBRANO, 100, 5, 2, 0, 0, 0), d) &&
           zle(K(C1_KOM_DOK_WYBRANO, 100, 0, 1, 0, 0, 0), d) && zle(K(C1_KOM_DOK_WYBRANO, 100, C1_DOK_NAZWA, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_DOK_WYBRANY, 0, 1, 0, 0, 0, 0), od) && ok(K(C1_KOM_DOK_WYBRANY, 100, 0, 0, 0, 0, 0), od) &&
           zle(K(C1_KOM_DOK_WYBRANY, 100, 1, 0, 0, 0, 0), od) && zle(K(C1_KOM_DOK_WYBRANY, 0, 2, 0, 0, 0, 0), od));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_DOK_WYBIERZ, d) && c1_komunikat_z_deskryptorem(C1_KOM_DOK_WYBRANO, d) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DOK_PROSBA, od));
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, C1_APL_NOTATKI, C1_TYP_TEKST, 0, 0, 0), od));
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, 0, 0, 0, C1_STREFA_OGOLNA, 0), od)); /* a zone's program asks */
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, 0, 0, 0, 0, 0), od)); /* 0.28.8: nobody waits any more — only all of it 0 */
    EXPECT(zle(K(C1_KOM_DOK_PROSBA, 0, 0, C1_TYP_TEKST, 0, 0, 0), od) && zle(K(C1_KOM_DOK_PROSBA, 0, 0, 0, 0, 0, 5), od));
    EXPECT(zle(K(C1_KOM_DOK_PROSBA, 0, C1_APL_NOTATKI, 0, 0, C1_STREFA_OGOLNA, 0), od)); /* two ask */
    EXPECT(ok(K(C1_KOM_DOK_WYNIK, C1_FOLDER_POBRANE, C1_KOM_DOK_NOWY, 0, (int32_t)C1_DOK_PIERWSZY, C1_TYP_PDF, 0), od));
    EXPECT(zle(K(C1_KOM_DOK_WYNIK, C1_FOLDER_POBRANE, C1_KOM_DOK_NOWY, 0, (int32_t)C1_DOK_PIERWSZY, C1_TYPY_MAKS + 1, 0), od));
    EXPECT(zle(K(C1_KOM_DOK_WYNIK, C1_FOLDER_POBRANE, C1_KOM_DOK_NAZWA, 0, 0, C1_TYP_PDF, 0), od)); /* a type of nothing new */
}

/* A program of a zone opens or saves a file: C1's window for it (0.28.5, ADR 0105; c1_kom_pobrane.c). */
static void okno_programu(void)
{
    const int32_t d = C1_KIER_DO_NADZORCY, o = C1_KIER_OD_NADZORCY;
    EXPECT(ok(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_OTWORZ, 0, 0, 0, 0), d) && ok(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_ZAPISZ, 9, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_OTWORZ, 9, 0, 0, 0), d)); /* a file to open has no name yet */
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_ZAPISZ, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_ZAPISZ, C1_DOK_NAZWA, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 1, 0, 0, 0, 0, 0), d) && zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_ZAPISZ + 1, 9, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 0, C1_OKNO_OTWORZ, 0, 0, 0, 0), d) && zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_OTWORZ, 0, 1, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO, 1, C1_OKNO_OTWORZ, 0, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_OKNO_PLIKOW, C1_STREFY_MAKS, C1_OKNO_ZAPISZ, 9, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_OKNO_PLIKOW, C1_STREFY_MAKS + 1, C1_OKNO_ZAPISZ, 9, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_OKNO_PLIKOW, 2, C1_OKNO_ZAPISZ, 9, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_POKAZ, C1_STREFY_MAKS, 0, 0, 0, 0, 0), o) && zle(K(C1_KOM_STREFA_POKAZ, 2, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_STREFA_POKAZ, 0, 0, 0, 0, 0, 0), o) && zle(K(C1_KOM_STREFA_POKAZ, C1_STREFY_MAKS + 1, 0, 0, 0, 0, 0), o) &&
           zle(K(C1_KOM_STREFA_POKAZ, 2, 1, 0, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_OKNO_PLIKOW_ODP, 2, C1_OKNO_ODMOWA, 0, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_OKNO_PLIKOW_ODP, 2, C1_OKNO_MIEJSCE, 0, 0, 0, 0), d)); /* the place comes from skarbiec */
    EXPECT(zle(K(C1_KOM_OKNO_PLIKOW_ODP, 0, C1_OKNO_ODMOWA, 0, 0, 0, 0), d));
    EXPECT(ok(K(C1_KOM_STREFA_OKNO_ODP, 3, C1_OKNO_ANULOWANE, 0, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_STREFA_OKNO_ODP, 3, C1_OKNO_MIEJSCE, 12, 9, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO_ODP, 3, C1_OKNO_MIEJSCE, 0, 9, 0, 0), o) && zle(K(C1_KOM_STREFA_OKNO_ODP, 3, C1_OKNO_MIEJSCE, 12, 0, 0, 0), o));
    EXPECT(zle(K(C1_KOM_STREFA_OKNO_ODP, 3, C1_OKNO_ODMOWA, 12, 0, 0, 0), o));
    EXPECT(ok(K(C1_KOM_SKARB_ZAPIS_STREFY, C1_FOLDER_DOKUMENTY, 2, 9, 0, 0, 0), d));
    EXPECT(zle(K(C1_KOM_SKARB_ZAPIS_STREFY, 0, 2, 9, 0, 0, 0), d) && zle(K(C1_KOM_SKARB_ZAPIS_STREFY, 1, 0, 9, 0, 0, 0), d) &&
           zle(K(C1_KOM_SKARB_ZAPIS_STREFY, 1, 2, 0, 0, 0, 0), d) && zle(K(C1_KOM_SKARB_ZAPIS_STREFY, 1, 2, 9, 0, 0, 0), o));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_STREFA_OKNO, d) && c1_komunikat_z_deskryptorem(C1_KOM_SKARB_ZAPIS_STREFY, d) &&
           c1_komunikat_z_deskryptorem(C1_KOM_STREFA_OKNO_ODP, o) && c1_komunikat_z_deskryptorem(C1_KOM_OKNO_PLIKOW, o) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_OKNO_PLIKOW_ODP, d));
}

void pliki_stref(void)
{
    przycisk();
    wybor_dla_strefy();
    okno_programu();
}
