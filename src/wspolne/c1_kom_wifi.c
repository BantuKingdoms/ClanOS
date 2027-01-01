/* C1 — checking the Wi-Fi messages (0.9.1, ADR 0041): nadzorca ↔ siec, nadzorca ↔ Ustawienia, Ustawienia → siec. */
#include "c1_kom_wew.h"

#include "c1_siec.h"
#include "c1_wifi.h"

/* SIEC_WIFI_SIEC / WIFI_SIEC: one network of the list. */
static int siec(const struct c1_komunikat *k)
{
    return k->obiekt < C1_WIFI_LISTA_MAKS && c1_wifi_pola_dobre(k->a, k->b, k->c, k->d, k->e);
}

/* SIEC_WIFI_NAZWA / WIFI_NAZWA: a part of a name; the whole name is checked when both parts are in. */
static int nazwa(const struct c1_komunikat *k)
{
    return k->obiekt < 2u * C1_WIFI_LISTA_MAKS && ((k->obiekt & 1u) == 0 || zera(k, 3));
}

static int karta(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_SIEC_KARTA_MAKS;
}

/* SSID, KLUCZ_CZESC: a part of 20 + 12 bytes (part 1: d, e = 0). */
static int czesc(const struct c1_komunikat *k)
{
    return k->obiekt <= 1 && (k->obiekt == 0 || zera(k, 3));
}

/* 0.9.1 step 2: joining a network (siec ↔ nadzorca, Ustawienia → siec). */
static int polaczenie(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e };
    uint8_t mac[6];
    switch (k->typ) {
    case C1_KOM_SIEC_WIFI_SSID:
    case C1_KOM_SIEC_WIFI_KLUCZ_CZESC:
        return kier == C1_KIER_DO_NADZORCY && czesc(k);
    case C1_KOM_SIEC_WIFI_POLACZ:
        c1_siec_mac_z_pol(k->a, k->b, mac);
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && w(k->b, 0, 0xFFFF) && c1_siec_mac_dobry(mac) &&
               w(k->c, C1_WIFI_MHZ_MIN, C1_WIFI_MHZ_MAKS) && w(k->d, 1, C1_WIFI_NAZWA_MAKS) &&
               w(k->e, C1_WIFI_TRYB_OTWARTA, C1_WIFI_TRYB_MAKS);
    case C1_KOM_SIEC_WIFI_ROZLACZ:
    case C1_KOM_SIEC_WIFI_OTWORZ:
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && zera(k, 0);
    case C1_KOM_SIEC_WIFI_KLUCZ:
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) &&
               ((k->a == 1 && k->b == 0 && k->c == C1_WIFI_SZYFR_CCMP && zera(k, 3)) ||
                (k->a == 2 && w(k->b, 1, 3) && w(k->c, C1_WIFI_SZYFR_CCMP, C1_WIFI_SZYFR_TKIP) && w(k->e, 0, 0xFFFF)) ||
                (k->a == 3 && w(k->b, 4, 5) && k->c == C1_WIFI_SZYFR_BIP && w(k->e, 0, 0xFFFF)));
    case C1_KOM_SIEC_WIFI_RADIO_USTAW:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && k->a == 0 && zera(k, 1);
    case C1_KOM_SIEC_WIFI_ZDARZENIE:
        if (kier != C1_KIER_OD_NADZORCY || !karta(k->obiekt))
            return 0;
        c1_siec_mac_z_pol(k->c, k->d, mac);
        switch (k->a) {
        case C1_WIFI_Z_LACZE:
            return k->b == 0 && w(k->d, 0, 0xFFFF) && c1_siec_mac_dobry(mac) && k->e == 0;
        case C1_WIFI_Z_NIEUDANE:
            return (k->b == -1 || w(k->b, 1, 0xFFFF)) && zera(k, 2);
        case C1_WIFI_Z_ROZLACZONO:
            return w(k->b, 0, 0xFFFF) && zera(k, 2);
        case C1_WIFI_Z_KLUCZ:
        case C1_WIFI_Z_OTWARTE:
            return w(k->b, C1_SIEC_BLAD_MIN, 0) && zera(k, 2);
        default:
            return k->a == C1_WIFI_Z_SKOJARZONO && zera(k, 1);
        }
    case C1_KOM_SIEC_WIFI_RADIO:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_SIEC_WIFI_EAPOL:
        return kier == C1_KIER_OD_NADZORCY && karta(k->obiekt) && zera(k, 0);
    case C1_KOM_SIEC_USTAWIENIA:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_WIFI_HASLO:
        return kier == C1_KIER_DO_SIECI && k->obiekt <= 3 && c1_wifi_haslo_pola_dobre((int)k->obiekt, p);
    case C1_KOM_WIFI_WYBRANA:
        return kier == C1_KIER_DO_SIECI && k->obiekt <= 1 && (k->obiekt == 0 || zera(k, 3));
    case C1_KOM_WIFI_POLACZ:
        return kier == C1_KIER_DO_SIECI && k->obiekt == 0 && w(k->a, C1_WIFI_OTWARTA, C1_WIFI_ZABEZP_MAKS) &&
               w(k->b, 1, C1_WIFI_NAZWA_MAKS) &&
               (k->c == 0 || w(k->c, C1_WIFI_HASLO_MIN, C1_WIFI_HASLO_MAKS)) && zera(k, 3);
    case C1_KOM_WIFI_ZAPOMNIJ:
        return kier == C1_KIER_DO_SIECI && k->obiekt == 0 && w(k->a, C1_WIFI_OTWARTA, C1_WIFI_ZABEZP_MAKS) &&
               w(k->b, 1, C1_WIFI_NAZWA_MAKS) && zera(k, 2);
    case C1_KOM_WIFI_POLACZENIE:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, C1_WIFI_P_BRAK, C1_WIFI_P_MAKS) &&
               w(k->b, -1, C1_WIFI_LISTA_MAKS - 1) && (k->b < 0 || k->a != C1_WIFI_P_BRAK) &&
               w(k->c, 0, 0xFFFF) && zera(k, 3);
    default:
        return 0;
    }
}

/* Wi-Fi; 0 also for a type of another group. */
int c1_kom_sprawdz_wifi(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_SIEC_WIFI_WYNIKI:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt >= 1 && k->obiekt <= C1_SIEC_KARTA_MAKS &&
               w(k->a, 0, C1_WIFI_JADRO_ODP) && w(k->b, 0, (int32_t)C1_WIFI_JADRO_MAKS) &&
               (k->a > 0 || k->b == 0) && w(k->c, 0, 1) && zera(k, 3);
    case C1_KOM_SIEC_WIFI_SIEC:
        return kier == C1_KIER_DO_NADZORCY && siec(k);
    case C1_KOM_WIFI_SIEC:
        return kier == C1_KIER_OD_NADZORCY && siec(k);
    case C1_KOM_SIEC_WIFI_NAZWA:
        return kier == C1_KIER_DO_NADZORCY && nazwa(k);
    case C1_KOM_WIFI_NAZWA:
        return kier == C1_KIER_OD_NADZORCY && nazwa(k);
    case C1_KOM_SIEC_WIFI_LISTA: /* 0.9.1 step 2: c=C1_WIFI_P_*, d=its network (-1: none), e=remembered (bit per network) */
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && w(k->a, 0, C1_WIFI_LISTA_MAKS) &&
               w(k->b, 0, C1_WIFI_REKORDY_MAKS) && w(k->c, C1_WIFI_P_BRAK, C1_WIFI_P_MAKS) && w(k->d, -1, k->a - 1) &&
               (k->d < 0 || k->c != C1_WIFI_P_BRAK) && w(k->e, 0, (1 << k->a) - 1);
    case C1_KOM_WIFI_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, C1_WIFI_BRAK, C1_WIFI_STAN_MAKS) &&
               w(k->b, 0, C1_WIFI_LISTA_MAKS) && (k->b == 0 || k->a == C1_WIFI_WLACZONE) && w(k->c, 0, 1) && zera(k, 3);
    case C1_KOM_WIFI_WLACZ:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_WIFI_SZUKAJ:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    default:
        return polaczenie(k, kier);
    }
}
