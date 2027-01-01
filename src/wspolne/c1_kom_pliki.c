/* C1 — checking messages of the helpers of Pliki and Podgląd: the USB stick (czytnik, ADR 0031; pisarz, ADR 0116) and the picture
 * decoder (dekoder, ADR 0032) (the split: c1_kom_wew.h). */
#include "c1_kom_wew.h"
#include "c1_pliki_strefy.h"

/* The USB sticks: nadzorca ↔ Pliki, Pliki ↔ czytnik (0.8.0 step 3, ADR 0031), a file opened from one (0.30.0, ADR 0116); 0 also for a type of another group. */
int c1_kom_sprawdz_pendrive(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    const int32_t maks = (int32_t)C1_DOK_KAWALEK;
    int pen_wpis = k->obiekt == 0 || (k->obiekt >= C1_DOK_PIERWSZY && k->obiekt <= C1_PEN_ID_MAKS);
    int nosnik = k->obiekt >= 1 && k->obiekt <= C1_PENDRIVE_MAKS;
    switch (k->typ) {
    case C1_KOM_PENDRIVE:
        return kier == C1_KIER_OD_NADZORCY && nosnik && w(k->a, 0, 1) && (k->a ? k->b >= 0 : k->b == 0) &&
               w(k->c, 0, k->a) && zera(k, 3);
    case C1_KOM_PENDRIVE_OTWORZ:
    case C1_KOM_PENDRIVE_PISZ:
    case C1_KOM_PENDRIVE_WYSUN:
        return kier == C1_KIER_DO_NADZORCY && nosnik && zera(k, 0);
    case C1_KOM_PENDRIVE_KANAL:
        return kier == C1_KIER_OD_NADZORCY && nosnik && zera(k, 0);
    case C1_KOM_PENDRIVE_PISARZ:
        return kier == C1_KIER_OD_NADZORCY && nosnik && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_PEN_ZAPOMNIJ:
        return kier == C1_KIER_DO_CZYTNIKA && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_PENDRIVE_PLIK:
        return kier == C1_KIER_DO_NADZORCY && pen_wpis && k->obiekt != 0 && w(k->a, 1, C1_PENDRIVE_MAKS) && k->e == 0 &&
               (k->b != 0 ? w(k->b, 1, C1_APL_MAKS) && zera(k, 2)
                          : w(k->c, 1, C1_STREFY_MAKS) && w(k->d, C1_PS_TRYB_WYSLIJ, C1_PS_TRYB_UPUSC));
    case C1_KOM_PEN_KLIENT:
        return kier == C1_KIER_OD_NADZORCY && pen_wpis && w(k->a, 0, C1_APL_MAKS) &&
               (k->a == 0 || k->a == C1_APL_PLIKI) == (k->obiekt == 0) && zera(k, 1);
    case C1_KOM_PEN_KLIENCI:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_PEN_KLIENTOW) && k->b >= 1 && zera(k, 2);
    case C1_KOM_PLIK_PENDRIVE:
        return kier == C1_KIER_OD_NADZORCY && pen_wpis && k->obiekt != 0 && w(k->a, 1, C1_PENDRIVE_MAKS) && zera(k, 1);
    case C1_KOM_PEN_SPIS:
        return kier == C1_KIER_DO_CZYTNIKA && pen_wpis && w(k->a, 0, C1_PEN_FOLDER_MAKS - 1) && zera(k, 1);
    case C1_KOM_PEN_CZYTAJ:
        return kier == C1_KIER_DO_CZYTNIKA && pen_wpis && k->obiekt != 0 && w(k->a, 0, (int32_t)C1_DOK_KAWALKI_MAKS - 1) &&
               zera(k, 1);
    case C1_KOM_PEN_STAN:
        return kier == C1_KIER_OD_CZYTNIKA && k->obiekt == 0 &&
               ((k->a == 12 || k->a == 16 || k->a == 32 || k->a == C1_WOL_EXFAT || k->a == C1_WOL_NTFS)
                    ? w(k->b, 0, C1_DOK_NAZWA - 1)
                    : k->a == 0 && w(k->b, C1_PEN_BLAD_MIN, -1)) &&
               zera(k, 2);
    case C1_KOM_PEN_LISTA:
        return kier == C1_KIER_OD_CZYTNIKA && pen_wpis && w(k->b, 0, C1_PEN_WPISOW) &&
               k->a == C1_PEN_LISTA_NAGL + k->b * C1_PEN_WPIS_BAJTY && w(k->c, 0, 1) &&
               w(k->d, 0, C1_PEN_FOLDER_MAKS - 1) && k->e == 0;
    case C1_KOM_PEN_PLIK:
        return kier == C1_KIER_OD_CZYTNIKA && pen_wpis && k->obiekt != 0 &&
               (k->c == 0 ? w(k->a, 1, C1_DOK_NAZWA - 1) : k->a == 0) && w(k->b, 0, maks) &&
               w(k->c, 0, (int32_t)C1_DOK_KAWALKI_MAKS - 1) &&
               rozmiar_pliku(k->d, k->e, (uint64_t)k->c * C1_DOK_KAWALEK + (uint64_t)k->b);
    case C1_KOM_PEN_WYNIK:
        return kier == C1_KIER_OD_CZYTNIKA && pen_wpis && (k->a == C1_KOM_PEN_SPIS || k->a == C1_KOM_PEN_CZYTAJ) &&
               w(k->b, C1_PEN_BLAD_MIN, -1) && zera(k, 2);
    default:
        return 0;
    }
}

/* Writing onto a stick: Pliki ↔ pisarz (0.30.0, ADR 0116 pkt 7); 0 also for a type of another group. */
int c1_kom_sprawdz_pisarz(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    int zadanie = kier == C1_KIER_DO_PISARZA && k->obiekt == 0, nazwa = w(k->b, 1, C1_DOK_NAZWA - 1);
    switch (k->typ) {
    case C1_KOM_PISZ_FOLDER:
        return zadanie && w(k->a, 0, C1_PEN_GLEBOKOSC) && nazwa && zera(k, 2);
    case C1_KOM_PISZ_PLIK:
        return zadanie && w(k->a, 0, C1_PEN_GLEBOKOSC) && nazwa && rozmiar_pliku(k->c, k->d, 0) && k->e == 0;
    case C1_KOM_PISZ_KAWALEK:
        return zadanie && (k->a == 0 ? k->b == 0 : w(k->a, 1, (int32_t)C1_DOK_KAWALEK) && w(k->b, 0, (int32_t)C1_DOK_KAWALKI_MAKS - 1)) &&
               zera(k, 2);
    case C1_KOM_PISZ_NAZWA:
        return zadanie && w(k->a, 1, C1_PEN_GLEBOKOSC + 1) && nazwa && zera(k, 2);
    case C1_KOM_PISZ_USUN:
        return zadanie && w(k->a, 1, C1_PEN_GLEBOKOSC + 1) && zera(k, 1);
    case C1_KOM_PISZ_STAN:
        return kier == C1_KIER_OD_PISARZA && k->obiekt == 0 && zera(k, 2) &&
               (c1_pen_zapisywalny(k->a) ? k->b == 0 : k->a == 0 && w(k->b, C1_PEN_BLAD_MIN, -1));
    case C1_KOM_PISZ_WYNIK:
        return kier == C1_KIER_OD_PISARZA && k->obiekt == 0 && w(k->a, C1_KOM_PISZ_FOLDER, C1_KOM_PISZ_USUN) &&
               w(k->b, C1_PEN_BLAD_MIN, 0) && w(k->e, 0, k->b == 0 && k->a != C1_KOM_PISZ_USUN) &&
               (k->e == 1 || (k->c == 0 && k->d == 0));
    default:
        return 0;
    }
}

/* The picture decoder: nadzorca ↔ Pliki, Pliki ↔ dekoder (0.8.0 step 4, ADR 0032); 0 also for a type of another group. */
int c1_kom_sprawdz_dekoder(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_DEKODER:
    case C1_KOM_DEKODER_KANAL:
        return kier == (k->typ == C1_KOM_DEKODER ? C1_KIER_DO_NADZORCY : C1_KIER_OD_NADZORCY) && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_DEK_OBRAZ:
        return kier == C1_KIER_DO_DEKODERA && w(k->a, 1, (int32_t)C1_DEK_MAKS_BAJTY) && w(k->b, 1, C1_DEK_MAKS_W) &&
               w(k->c, 1, C1_DEK_MAKS_H) && zera(k, 3);
    case C1_KOM_DEK_KAWALEK:
        return kier == C1_KIER_DO_DEKODERA && w(k->a, 0, (int32_t)(C1_DEK_MAKS_BAJTY / C1_DOK_KAWALEK) - 1) &&
               w(k->b, 1, (int32_t)C1_DOK_KAWALEK) && zera(k, 2);
    case C1_KOM_DEK_CZESC:
        return kier == C1_KIER_DO_DEKODERA && w(k->a, 0, (int32_t)C1_DEK_MAKS_PIKSELI) && w(k->b, 0, (int32_t)C1_DEK_MAKS_PIKSELI) &&
               w(k->c, 1, (int32_t)C1_DEK_MAKS_PIKSELI) && w(k->d, 1, (int32_t)C1_DEK_MAKS_PIKSELI) &&
               (uint64_t)k->c * (uint64_t)k->d <= C1_DEK_MAKS_PIKSELI && zera(k, 4);
    case C1_KOM_DEK_PIKSELE:
        return kier == C1_KIER_OD_DEKODERA && w(k->a, 1, C1_DEK_MAKS_W) && w(k->b, 1, C1_DEK_MAKS_H) &&
               w(k->c, k->a, (int32_t)C1_DEK_MAKS_PIKSELI) && w(k->d, k->b, (int32_t)C1_DEK_MAKS_PIKSELI) &&
               (uint64_t)k->c * (uint64_t)k->d <= C1_DEK_MAKS_PIKSELI && zera(k, 4);
    case C1_KOM_DEK_BLAD:
        return kier == C1_KIER_OD_DEKODERA && w(k->a, C1_DEK_BLAD_MIN, C1_DEK_BLAD_FORMAT) &&
               (k->a == C1_DEK_BLAD_DUZY ? w(k->b, 1, C1_DEK_MPX_MAKS) : k->b == 0) && zera(k, 2);
    default:
        return 0;
    }
}
