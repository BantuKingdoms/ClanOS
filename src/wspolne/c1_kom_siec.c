/* C1 — checking the messages between nadzorca and the service siec (0.9.0 step 6, ADR 0039; the split: c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_siec.h"

#include <string.h>

static int karta(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_SIEC_KARTA_MAKS;
}

/* nadzorca ↔ siec; 0 also for a type of another group. */
int c1_kom_sprawdz_siec(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    uint8_t mac[6];
    switch (k->typ) {
    case C1_KOM_SIEC_KABEL:
        c1_siec_mac_z_pol(k->a, k->b, mac);
        return kier == C1_KIER_OD_NADZORCY && karta(k->obiekt) && w(k->b, 0, 0xFFFF) && c1_siec_mac_dobry(mac) &&
               zera(k, 2);
    case C1_KOM_SIEC_ROZLACZONO:
        return kier == C1_KIER_OD_NADZORCY && karta(k->obiekt) && w(k->a, C1_SIEC_KABEL_WYJETY, C1_SIEC_WIFI_ROZLACZONE) &&
               zera(k, 1);
    case C1_KOM_SIEC_ADRES:
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) &&
               c1_siec_adres_dobry((uint32_t)k->a, k->b, (uint32_t)k->c) &&
               w(k->d, C1_SIEC_DZIERZAWA_MIN, C1_SIEC_DZIERZAWA_MAKS) &&
               (k->e == 0 || c1_siec_serwer_dobry((uint32_t)k->e));
    case C1_KOM_SIEC_ZWOLNIJ:
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && zera(k, 0);
    case C1_KOM_SIEC_WYNIK:
        return kier == C1_KIER_OD_NADZORCY && karta(k->obiekt) &&
               (k->a == C1_KOM_SIEC_ADRES || k->a == C1_KOM_SIEC_ZWOLNIJ || k->a == C1_KOM_SIEC_ZEGAR) &&
               w(k->b, C1_SIEC_BLAD_MIN, 0) && zera(k, 2);
    case C1_KOM_SIEC_CZAS_GNIAZDO:
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && c1_siec_serwer_dobry((uint32_t)k->a) &&
               w(k->b, 0, C1_SIEC_ZRODLA_MAKS - 1) && zera(k, 2);
    case C1_KOM_SIEC_GNIAZDO:
        return kier == C1_KIER_OD_NADZORCY && karta(k->obiekt) && c1_siec_serwer_dobry((uint32_t)k->a) &&
               w(k->b, 0, C1_SIEC_ZRODLA_MAKS - 1) && w(k->c, C1_SIEC_BLAD_MIN, 0) && zera(k, 3);
    case C1_KOM_SIEC_ZEGAR: {
        int64_t s = (int64_t)c1_kom_u64(k->a, k->b);
        return kier == C1_KIER_DO_NADZORCY && karta(k->obiekt) && s >= C1_SIEC_CZAS_MIN && s <= C1_SIEC_CZAS_MAKS &&
               w(k->c, 0, 999999999) && w(k->d, 2, C1_SIEC_ZRODLA_MAKS) && k->e == 0;
    }
    case C1_KOM_SIEC_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, C1_SIEC_BRAK_KARTY, C1_SIEC_STAN_MAKS) &&
               w(k->b, 0, C1_SIEC_LISTA_MAKS) && w(k->c, 0, 0x7fffffff) &&
               (k->c == 0 || k->a == C1_SIEC_POLACZONO || k->a == C1_SIEC_WIFI_POLACZONO) && w(k->d, 0, 0x7fffffff) &&
               (k->a == C1_SIEC_WIFI_POLACZONO ? w(k->e, 1, 4) : k->e == 0);
    case C1_KOM_SIEC_NAZWA: /* 0.20.7: a part of the name; the whole name is checked by gui */
        return kier == C1_KIER_OD_NADZORCY && k->obiekt <= 1 && (k->obiekt == 0 || zera(k, 3));
    case C1_KOM_SIEC_KARTA:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt < C1_SIEC_LISTA_MAKS &&
               w(k->b, C1_SIEC_PRZEWODOWA, C1_SIEC_INNA) && w(k->c, 0, C1_SIEC_KF_WSZYSTKIE) &&
               (!(k->c & C1_SIEC_KF_KABEL) || (k->b == C1_SIEC_PRZEWODOWA && (k->c & C1_SIEC_KF_STEROWNIK))) &&
               (!(k->c & C1_SIEC_KF_AKTYWNA) || (k->b == C1_SIEC_PRZEWODOWA && (k->c & C1_SIEC_KF_KABEL)) ||
                (k->b == C1_SIEC_WIFI && (k->c & C1_SIEC_KF_STEROWNIK))) &&
               (!(k->c & (C1_SIEC_KF_RATUNEK | C1_SIEC_KF_MILCZY)) || /* not a card in use, one of the two */
                !(k->c & (C1_SIEC_KF_AKTYWNA | C1_SIEC_KF_USB | C1_SIEC_KF_KABEL))) &&
               (!(k->c & C1_SIEC_KF_BEZ_ZGODY) || /* 0.31.0: on USB, with a driver — and off; 0.32.3: Wi-Fi too */
                (k->b != C1_SIEC_INNA && k->c == (C1_SIEC_KF_BEZ_ZGODY | C1_SIEC_KF_USB | C1_SIEC_KF_STEROWNIK))) &&
               (k->c & (C1_SIEC_KF_RATUNEK | C1_SIEC_KF_MILCZY)) != (C1_SIEC_KF_RATUNEK | C1_SIEC_KF_MILCZY) && zera(k, 3);
    case C1_KOM_SIEC_SZCZEGOLY:
        c1_siec_mac_z_pol(k->c, k->d, mac);
        return kier == C1_KIER_OD_NADZORCY && k->obiekt < C1_SIEC_LISTA_MAKS && w(k->a, 0, C1_SIEC_PREDKOSC_MAKS) &&
               w(k->b, C1_SIEC_DUPLEKS_NIEZNANY, C1_SIEC_DUPLEKS_PELNY) && w(k->d, 0, 0xFFFF) && c1_siec_mac_dobry(mac) &&
               k->e == 0;
    case C1_KOM_SIEC_STEROWNIK: {
        char t[C1_SIEC_STEROWNIK_MAKS];
        const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e };
        memcpy(t, p, sizeof t);
        return kier == C1_KIER_OD_NADZORCY && k->obiekt < C1_SIEC_LISTA_MAKS && c1_siec_sterownik_dobry(t);
    }
    case C1_KOM_SIEC_ADRESY:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt < C1_SIEC_LISTA_MAKS &&
               c1_siec_adres_dobry((uint32_t)k->a, k->b, (uint32_t)k->c) && zera(k, 3);
    default:
        return 0;
    }
}
