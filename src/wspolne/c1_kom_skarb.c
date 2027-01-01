/* C1 — checking messages of skarbiec and its clients: the vault, the user's files, the file picker (ADR 0015, 0029,
 * 0030; the split: c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_uslugi.h"

/* Messages of skarbiec and its clients; 0 also for a type of another group. */
int c1_kom_sprawdz_skarb(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_SKARB_CZYTAJ:
    case C1_KOM_SKARB_USUN:
        return kier == C1_KIER_DO_SKARBCA && c1_ob_poprawny(k->obiekt) && zera(k, 0);
    case C1_KOM_SKARB_ZAPISZ: /* a piece of a zone's disk (of an application's image): never more than one piece */
        return kier == C1_KIER_DO_SKARBCA && c1_ob_poprawny(k->obiekt) &&
               w(k->a, 0, c1_ob_dlugosc_maks(k->obiekt)) && zera(k, 1);
    case C1_KOM_SKARB_ODBLOKUJ:
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 1 && w(k->a, 1, C1_HASLO_MAKS) && zera(k, 1);
    case C1_KOM_SKARB_HASLO:
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 1 && w(k->a, 2, 2 * C1_HASLO_MAKS + 2) && zera(k, 1);
    case C1_KOM_SKARB_INFO:
    case C1_KOM_SKARB_POWIEKSZ:
    case C1_KOM_SKARB_PODZIAL:
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 1 && zera(k, 0);
    case C1_KOM_SKARB_CZESC:
        return kier == C1_KIER_OD_SKARBCA && k->obiekt >= 1 && k->obiekt <= C1_CZESCI_MAKS &&
               k->a >= 0 && w(k->b, 0, k->obiekt >= C1_CZESC_STREFY ? 0 : C1_DOK_MAKS) &&
               zera(k, 2);
    case C1_KOM_SKARB_ZWOLNIONO:
    case C1_KOM_POWIEKSZ_DANE:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_SKARB_MIEJSCE:
        return kier == C1_KIER_OD_SKARBCA && k->obiekt == 1 && w(k->b, 0, C1_PAMIEC_MAKS_MIB) && w(k->a, 0, k->b) &&
               w(k->c, 0, C1_DOK_MAKS) && w(k->d, 0, C1_PAMIEC_MAKS_MIB) && w(k->e, 0, 1);
    case C1_KOM_SKARB_EPOKA: /* 0.13.0 step 2 (ADR 0057): the id is any 8 bytes but zeros */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && (k->a != 0 || k->b != 0) &&
               c1_kom_u64(k->c, k->d) < (1ull << 62) && w(k->e, 0, 1);
    case C1_KOM_SKARB_STAN: /* 0.21.5: nadzorca passes it to ekran too (the vault opened after the password) */
        return (kier == C1_KIER_DO_NADZORCY || kier == C1_KIER_STEROWANIE) && k->obiekt == 0 && w(k->a, C1_SKARB_TRWALY, C1_SKARB_ZABLOKOWANY) &&
               w(k->b, 0, 1) && zera(k, 2);
    case C1_KOM_SKARB_URUCHOM:
        return kier == C1_KIER_DO_NADZORCY && (k->obiekt == 0 || (k->obiekt >= C1_DOK_PIERWSZY && k->obiekt <= C1_DOK_ID_MAKS)) &&
               w(k->a, 1, C1_APL_MAKS) && zera(k, 1);
    case C1_KOM_SKARB_DANE:
        return kier == C1_KIER_OD_SKARBCA && c1_ob_poprawny(k->obiekt) &&
               w(k->a, 0, c1_ob_dlugosc_maks(k->obiekt)) && zera(k, 1);
    case C1_KOM_SKARB_WYNIK:
        return kier == C1_KIER_OD_SKARBCA && c1_ob_poprawny(k->obiekt) &&
               (w(k->a, C1_KOM_SKARB_CZYTAJ, C1_KOM_SKARB_INFO) || k->a == C1_KOM_SKARB_POWIEKSZ ||
                k->a == C1_KOM_SKARB_PODZIAL) &&
               w(k->b, C1_MAG_WYNIK_MIN, 0) &&
               w(k->c, C1_SKARB_TRWALY, C1_SKARB_ZABLOKOWANY) && w(k->d, 0, 3) && w(k->e, 0, C1_HASLO_PRZERWA);
    default:
        return 0;
    }
}

int c1_kom_dok_prosba(int typ)
{
    return (typ >= C1_KOM_DOK_SPIS && typ <= C1_KOM_DOK_OPROZNIJ) || (typ >= C1_KOM_DOK_OTWORZ && typ <= C1_KOM_DOK_WYBRANO) ||
           typ == C1_KOM_DOK_KAWALEK || typ == C1_KOM_DOK_KONIEC || typ == C1_KOM_DOK_CZAS ||
           typ == C1_KOM_DOK_DO_STREFY;
}

/* Opening a file for an application, the file picker (0.8.0 step 2, ADR 0030); 0 also for another type. */
static int sprawdz_wybor(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_DOK_OTWORZ:
        return kier == C1_KIER_DO_SKARBCA && wpis_uzytkownika(k->obiekt) && w(k->a, 1, C1_APL_MAKS) &&
               k->a != C1_APL_PLIKI && zera(k, 1);
    case C1_KOM_DOK_WYBIERZ:
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 0 && w(k->a, 0, C1_TYPY_MAKS) && w(k->b, 0, C1_RODZINY_MAKS) &&
               (k->a == 0 || k->b == 0) && w(k->c, 0, C1_STREFY_MAKS) && w(k->d, 0, C1_DOK_NAZWA - 1) &&
               (k->d == 0 || (k->a == 0 && k->b == 0 && k->c != 0)) && k->e == 0;
    case C1_KOM_DOK_WYBRANO:
        return kier == C1_KIER_DO_SKARBCA && w(k->a, 0, C1_DOK_NAZWA - 1) &&
               (k->a == 0 ? (k->obiekt == 0 || wpis_uzytkownika(k->obiekt)) && k->b == 0 : wpis(k->obiekt) && w(k->b, 0, 1)) &&
               zera(k, 2);
    case C1_KOM_DOK_WYBRANY:
        return kier == C1_KIER_OD_SKARBCA && (k->obiekt == 0 ? w(k->a, 0, 1) : wpis_uzytkownika(k->obiekt) && k->a == 0) &&
               zera(k, 1);
    case C1_KOM_DOK_PROSBA:
        return kier == C1_KIER_OD_SKARBCA && k->obiekt == 0 && w(k->a, 0, C1_APL_MAKS) && w(k->b, 0, C1_TYPY_MAKS) &&
               w(k->c, 0, C1_RODZINY_MAKS) && (k->b == 0 || k->c == 0) && w(k->d, 0, C1_STREFY_MAKS) &&
               ((k->a == 0) == (k->d != 0) || zera(k, 0)) && w(k->e, 0, C1_DOK_NAZWA - 1) &&
               (k->e == 0 || (k->a == 0 && k->b == 0 && k->c == 0));
    default:
        return 0;
    }
}

/* "More pieces follow" (0.8.1 step 4): 0, or 1 with a whole piece. */
static int dalej(int32_t flaga, int32_t dlugosc)
{
    return flaga == 0 || (flaga == 1 && dlugosc == (int32_t)C1_DOK_KAWALEK);
}

/* Messages about the user's files (0.8.0, ADR 0029); 0 also for a type of another group. */
int c1_kom_sprawdz_dok(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    const int32_t maks = (int32_t)C1_DOK_KAWALEK; /* content travels in pieces (0.8.1 step 4) */
    if (k->typ == C1_KOM_DOK_KAWALEK)
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 0 && w(k->a, 1, maks) && zera(k, 1);
    if (k->typ == C1_KOM_DOK_KONIEC)
        return kier == C1_KIER_DO_SKARBCA && k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    if (k->typ == C1_KOM_DOK_CZAS)
        return kier == C1_KIER_DO_SKARBCA && wpis_uzytkownika(k->obiekt) && c1_kom_u64(k->a, k->b) >= 1 &&
               c1_kom_u64(k->a, k->b) <= C1_DOK_CZAS_MAKS && zera(k, 2);
    if (k->typ < C1_KOM_DOK_SPIS || k->typ > C1_KOM_DOK_ZMIANA)
        return sprawdz_wybor(k, kier);
    if (kier != (k->typ < C1_KOM_DOK_LISTA ? C1_KIER_DO_SKARBCA : C1_KIER_OD_SKARBCA))
        return 0;
    switch (k->typ) {
    case C1_KOM_DOK_SPIS:
    case C1_KOM_DOK_OPROZNIJ:
    case C1_KOM_DOK_ZMIANA:
        return k->obiekt == 0 && zera(k, 0);
    case C1_KOM_DOK_CZYTAJ:
        return wpis_uzytkownika(k->obiekt) && w(k->a, 1, (int32_t)C1_DOK_KAWALEK) &&
               w(k->b, 0, (int32_t)C1_DOK_KAWALKI_MAKS - 1) && zera(k, 2);
    case C1_KOM_DOK_NOWY:
        return wpis(k->obiekt) && w(k->a, C1_DOK_PLIK, C1_DOK_FOLDER) && w(k->b, 1, C1_DOK_NAZWA - 1) &&
               w(k->c, 0, k->a == C1_DOK_FOLDER ? 0 : maks) && (k->d == 0 || (k->a == C1_DOK_PLIK && c1_poch_dobre(k->d))) &&
               (k->a == C1_DOK_FOLDER ? k->e == 0 : dalej(k->e, k->c));
    case C1_KOM_DOK_ZAPISZ:
        return wpis_uzytkownika(k->obiekt) && w(k->a, 0, maks) && dalej(k->b, k->a) && w(k->c, 0, 1) && k->d >= 0 && zera(k, 4);
    case C1_KOM_DOK_NAZWA:
        return wpis_uzytkownika(k->obiekt) && w(k->a, 1, C1_DOK_NAZWA - 1) && w(k->b, 0, 1) && zera(k, 2);
    case C1_KOM_DOK_PRZENIES:
        return wpis_uzytkownika(k->obiekt) && k->a >= 1 && wpis((uint32_t)k->a) && w(k->b, 0, 1) && zera(k, 2);
    case C1_KOM_DOK_PRZYWROC:
        return wpis_uzytkownika(k->obiekt) && (k->a == 0 || wpis((uint32_t)k->a)) && zera(k, 1);
    case C1_KOM_DOK_KOSZ:
    case C1_KOM_DOK_USUN:
        return wpis_uzytkownika(k->obiekt) && zera(k, 0);
    case C1_KOM_DOK_LISTA:
        return k->obiekt == 0 && w(k->a, C1_DOK_LISTA_NAGL, C1_DOK_LISTA_MAKS) && w(k->b, 0, C1_DOK_MAKS) &&
               k->a == C1_DOK_LISTA_NAGL + k->b * C1_DOK_WPIS_BAJTY && zera(k, 2);
    case C1_KOM_DOK_TRESC:
        return wpis_uzytkownika(k->obiekt) && w(k->a, 0, (int32_t)C1_DOK_KAWALEK) &&
               w(k->b, 0, (int32_t)C1_DOK_KAWALKI_MAKS - 1) && rozmiar_pliku(k->c, k->d, (uint64_t)k->b * C1_DOK_KAWALEK + (uint64_t)k->a) && k->e == 0;
    case C1_KOM_DOK_WYNIK:
        return (k->obiekt == 0 || wpis(k->obiekt)) && c1_kom_dok_prosba(k->a) &&
               (w(k->b, C1_MAG_WYNIK_MIN, 0) || w(k->b, C1_DOK_BLAD_MIN, C1_DOK_BLAD_NAZWA)) &&
               (k->c == 0 || ((k->a == C1_KOM_DOK_NOWY || k->a == C1_KOM_DOK_KONIEC) && k->b == 0 && k->c >= C1_DOK_PIERWSZY)) &&
               w(k->d, 0, k->c != 0 ? C1_TYPY_MAKS : 0) && k->e == 0;
    default:
        return 0;
    }
}
