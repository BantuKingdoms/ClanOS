/* C1 — the message of the services (c1_komunikat.h): making one, checking one field by field. The checks of each
 * group of messages are in c1_kom_<channel>.c (0.9.0 step 2); what they share: c1_kom_wew.h. */
#include "c1_komunikat.h"

#include <string.h>

#include "c1_kom_wew.h"

struct c1_komunikat c1_komunikat_nowy(enum c1_komunikat_typ typ, uint32_t obiekt, int32_t a, int32_t b, int32_t c,
                                      int32_t d, int32_t e)
{
    struct c1_komunikat k;
    memset(&k, 0, sizeof k);
    k.wersja = C1_KOMUNIKAT_WERSJA;
    k.typ = (uint16_t)typ;
    k.dlugosc = (uint8_t)sizeof k;
    k.obiekt = obiekt;
    k.a = a;
    k.b = b;
    k.c = c;
    k.d = d;
    k.e = e;
    return k;
}

/* Every type belongs to exactly one group: the others answer 0. The groups, by channel: c1_kom_*.c (0.9.0 step 2). */
static int sprawdz_typ(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    return c1_kom_sprawdz_sterowanie(k, kier) || c1_kom_sprawdz_skarb(k, kier) || c1_kom_sprawdz_dok(k, kier) ||
           c1_kom_sprawdz_ekran(k, kier) || c1_kom_sprawdz_nadzorca(k, kier) || c1_kom_sprawdz_pendrive(k, kier) ||
           c1_kom_sprawdz_pisarz(k, kier) || c1_kom_sprawdz_dekoder(k, kier) || c1_kom_sprawdz_siec(k, kier) || c1_kom_sprawdz_wifi(k, kier) ||
           c1_kom_sprawdz_strefa(k, kier) || c1_kom_sprawdz_filmy(k, kier) ||
           c1_kom_sprawdz_posrednik(k, kier) || c1_kom_sprawdz_pobrane(k, kier) || c1_kom_sprawdz_dzwiek(k, kier) ||
           c1_kom_sprawdz_muzyka(k, kier) || c1_kom_sprawdz_sen(k, kier) || c1_kom_sprawdz_lacznik(k, kier) ||
           c1_kom_sprawdz_bluetooth(k, kier) || c1_kom_sprawdz_powiad(k, kier) || c1_kom_sprawdz_ladowacz(k, kier);
}

int c1_komunikat_sprawdz(const void *buf, size_t len, enum c1_kanal_kierunek kierunek, struct c1_komunikat *out)
{
    struct c1_komunikat k = { 0 };
    int dobry = buf != NULL && len == sizeof k;

    if (dobry)
        memcpy(&k, buf, sizeof k); /* before `out` is cleared: it may be the same place */
    memset(out, 0, sizeof *out);
    if (!dobry)
        return -1;
    if (k.wersja != C1_KOMUNIKAT_WERSJA || k.dlugosc != sizeof k || k.zarezerwowane != 0 || !sprawdz_typ(&k, kierunek))
        return -1;
    *out = k;
    return 0;
}

int c1_komunikat_z_deskryptorem(uint16_t typ, enum c1_kanal_kierunek kierunek)
{
    return ((typ == C1_KOM_KLIENT || typ == C1_KOM_PODSWIETLENIE || typ == C1_KOM_ZNAKI) && kierunek == C1_KIER_STEROWANIE) ||
           (typ == C1_KOM_ZNAKI && kierunek == C1_KIER_OD_EKRANU) || /* 0.31.0 */
           (typ == C1_KOM_POWIERZCHNIA && kierunek == C1_KIER_DO_EKRANU) ||
           (typ == C1_KOM_TEST_GNIAZDO && kierunek == C1_KIER_OD_NADZORCY) ||
           (typ == C1_KOM_SKARB_KLIENT && kierunek == C1_KIER_STEROWANIE) ||
           (typ == C1_KOM_SKARB_ZAPISZ && kierunek == C1_KIER_DO_SKARBCA) ||
           (typ == C1_KOM_AKT_OPIS && kierunek == C1_KIER_OD_NADZORCY) || /* 0.10.5 step 2b: the announcement */
           (typ == C1_KOM_SKARB_ODBLOKUJ && kierunek == C1_KIER_DO_SKARBCA) ||
           (typ == C1_KOM_SKARB_HASLO && kierunek == C1_KIER_DO_SKARBCA) ||
           (typ == C1_KOM_SKARB_DANE && kierunek == C1_KIER_OD_SKARBCA) ||
           (typ == C1_KOM_BATERIA_ARCH && kierunek == C1_KIER_OD_NADZORCY) ||
           ((typ == C1_KOM_DOK_NOWY || typ == C1_KOM_DOK_ZAPISZ || typ == C1_KOM_DOK_NAZWA || typ == C1_KOM_DOK_KAWALEK ||
             typ == C1_KOM_DOK_WYBIERZ || typ == C1_KOM_DOK_WYBRANO) && /* 0.28.5: the name of a file to save */
            kierunek == C1_KIER_DO_SKARBCA) ||
           ((typ == C1_KOM_DOK_LISTA || typ == C1_KOM_DOK_TRESC || typ == C1_KOM_DOK_PROSBA) && kierunek == C1_KIER_OD_SKARBCA) ||
           ((typ == C1_KOM_PENDRIVE_KANAL || typ == C1_KOM_DEKODER_KANAL) && kierunek == C1_KIER_OD_NADZORCY) ||
           (typ == C1_KOM_TAPETA_ZDJECIE && kierunek == C1_KIER_DO_EKRANU) ||
           (typ == C1_KOM_STREFA_BUFOR && kierunek == C1_KIER_DO_EKRANU) || /* 0.10.11 step 2: a buffer of the card */
           (typ == C1_KOM_SCHOWEK_USTAW && kierunek == C1_KIER_DO_EKRANU) || /* 0.11.0 step 5: the clipboard's text */
           (typ == C1_KOM_SCHOWEK && kierunek == C1_KIER_OD_EKRANU) ||
           (typ == C1_KOM_OPIS && kierunek == C1_KIER_DO_EKRANU) ||       /* 0.10.2 step 2: the elements, memfd */
           (typ == C1_KOM_OPIS_EKRANU && kierunek == C1_KIER_OD_EKRANU) || /* …and the whole screen's */
           (typ == C1_KOM_DEK_KAWALEK && kierunek == C1_KIER_DO_DEKODERA) ||
           (typ == C1_KOM_MUZYKA_KANAL && kierunek == C1_KIER_OD_NADZORCY) || /* 0.17.5: Muzyka's music decoder */
           (typ == C1_KOM_DEKM_KAWALEK && kierunek == C1_KIER_DO_DEKODERA_MUZYKI) ||
           ((typ == C1_KOM_DEKM_OPIS || typ == C1_KOM_DEKM_PROBKI) && kierunek == C1_KIER_OD_DEKODERA_MUZYKI) ||
           (typ == C1_KOM_FILMY_OKNO && kierunek == C1_KIER_DO_FILMOW) || /* 0.10.9 step 2: the decoder's window */
           ((typ == C1_KOM_POSR_OKNO || typ == C1_KOM_POSR_WSPOLNA) && kierunek == C1_KIER_DO_POSREDNIKA) ||
           (typ == C1_KOM_POSR_DMABUF && kierunek == C1_KIER_OD_POSREDNIKA) || /* …and a buffer for the VMM */
           ((typ == C1_KOM_LACZNIK_OKNO || typ == C1_KOM_LACZNIK_DNS) && kierunek == C1_KIER_DO_LACZNIKA) || /* 0.31.0 */
           ((typ == C1_KOM_BT_GNIAZDO || typ == C1_KOM_BT_KLIENT || typ == C1_KOM_BT_KANAL) &&
            kierunek == C1_KIER_OD_NADZORCY) || /* 0.31.5: Bluetooth */
           (typ == C1_KOM_DEK_PIKSELE && kierunek == C1_KIER_OD_DEKODERA) ||
           ((typ == C1_KOM_DZWIEK_KARTA || typ == C1_KOM_DZWIEK_KLIENT) && kierunek == C1_KIER_STEROWANIE) ||
           (typ == C1_KOM_DZWIEK_OTWORZ && kierunek == C1_KIER_DO_DZWIEKU) ||  /* …the ring of a stream */
           (typ == C1_KOM_DZWIEK_KANAL && kierunek == C1_KIER_OD_NADZORCY) ||  /* …gui's channel to dzwiek */
           ((typ == C1_KOM_STREFA_PLIK || typ == C1_KOM_STREFA_PLIK_KAWALEK || typ == C1_KOM_SKARB_DO_STREFY ||
             typ == C1_KOM_STREFA_OKNO || typ == C1_KOM_SKARB_ZAPIS_STREFY || typ == C1_KOM_STREFA_POWIAD) &&
            kierunek == C1_KIER_DO_NADZORCY) || /* 0.11.0 steps 2, 3 */
           ((typ == C1_KOM_STREFA_DO_PLIK || typ == C1_KOM_STREFA_DO_KAWALEK || typ == C1_KOM_STREFA_OKNO_ODP) &&
            kierunek == C1_KIER_OD_NADZORCY) ||
           ((typ == C1_KOM_POBRANIE || typ == C1_KOM_OKNO_PLIKOW || typ == C1_KOM_POWIADOMIENIE) &&
            kierunek == C1_KIER_OD_NADZORCY) || /* step 2: the name of a file from a zone */
           ((typ == C1_KOM_PEN_LISTA || typ == C1_KOM_PEN_PLIK || typ == C1_KOM_PEN_STAN) && kierunek == C1_KIER_OD_CZYTNIKA) ||
           (typ == C1_KOM_PENDRIVE_PLIK && kierunek == C1_KIER_DO_NADZORCY) || /* 0.30.0: a file opened from a stick */
           ((typ == C1_KOM_PEN_KLIENT || typ == C1_KOM_PLIK_PENDRIVE || typ == C1_KOM_PENDRIVE_PISARZ) &&
            kierunek == C1_KIER_OD_NADZORCY) ||
           ((typ == C1_KOM_PISZ_FOLDER || typ == C1_KOM_PISZ_PLIK || typ == C1_KOM_PISZ_KAWALEK || typ == C1_KOM_PISZ_NAZWA ||
             typ == C1_KOM_PISZ_USUN) && kierunek == C1_KIER_DO_PISARZA) ||
           ((typ == C1_KOM_LAD_ZAMONTUJ || typ == C1_KOM_LAD_ALIAS) && kierunek == C1_KIER_DO_LADOWACZA) || /* 0.33.0 */
           ((typ == C1_KOM_SIEC_KABEL || typ == C1_KOM_SIEC_GNIAZDO || typ == C1_KOM_SIEC_WIFI_WYNIKI ||
             typ == C1_KOM_SIEC_WIFI_EAPOL || typ == C1_KOM_SIEC_USTAWIENIA || /* 0.9.1 step 2: EAPOL, Ustawienia */
             typ == C1_KOM_STREFA_GNIAZDO) && /* 0.10.0 step 2: a socket for a zone's connection */
            kierunek == C1_KIER_OD_NADZORCY);
}

int c1_komunikat_ma_deskryptor(const struct c1_komunikat *k, enum c1_kanal_kierunek kierunek)
{
    int32_t nazwa = 1; /* its length, bytes (0: no memfd); the other types: by the type alone */
    if (k->typ == C1_KOM_DOK_WYBIERZ)
        nazwa = k->d;
    else if (k->typ == C1_KOM_DOK_WYBRANO)
        nazwa = k->a;
    else if (k->typ == C1_KOM_DOK_PROSBA)
        nazwa = k->e;
    else if (k->typ == C1_KOM_PENDRIVE_PISARZ || k->typ == C1_KOM_PISZ_KAWALEK)
        nazwa = k->a;
    else if (k->typ == C1_KOM_PEN_STAN)
        nazwa = k->a != 0 ? k->b : 0;
    else if (k->typ == C1_KOM_STREFA_POWIAD)
        nazwa = k->a;
    else if (k->typ == C1_KOM_STREFA_OKNO || k->typ == C1_KOM_OKNO_PLIKOW || k->typ == C1_KOM_POWIADOMIENIE)
        nazwa = k->b;
    else if (k->typ == C1_KOM_STREFA_OKNO_ODP)
        nazwa = k->c;
    return nazwa != 0 && c1_komunikat_z_deskryptorem(k->typ, kierunek);
}
