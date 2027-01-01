/* C1 — checking the messages between nadzorca and the VMM of a zone (0.10.0 step 2, ADR 0043 T9: the browser's
 * connections; the split: c1_kom_wew.h). The VMM runs hostile code's requests through it: every field is checked here,
 * the address once more by nadzorca against the network it has (c1_siec_dla_strefy). Since 0.10.0 step 5 also the
 * sessions as the user set them (nadzorca ↔ Ustawienia, nadzorca → gui and ekran) and the deletion of a session's
 * data (nadzorca ↔ skarbiec). */
#include "c1_kom_wew.h"

#include <string.h>

#include "c1_napis.h"
#include "c1_siec.h"

int c1_strefa_nazwa_dobra(const char n[C1_STREFA_NAZWA_MAKS])
{
    const unsigned char *u = (const unsigned char *)n;
    size_t dl = strnlen(n, C1_STREFA_NAZWA_MAKS);
    if (dl == 0 || u[0] == ' ' || u[dl - 1] == ' ')
        return 0;
    for (size_t j = dl; j < C1_STREFA_NAZWA_MAKS; j++)
        if (u[j] != 0)
            return 0;
    return c1_napis_dobry(n, dl);
}

static int strefa(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_STREFY_MAKS;
}

/* The bits of the zones that exist. */
#define STREFY_BITY ((int32_t)((1u << C1_STREFY_MAKS) - 1))

/* The sessions (0.10.0 step 5); 0 also for another type. */
static int sesje(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_STREFY_STAN:
        return (kier == C1_KIER_OD_NADZORCY || kier == C1_KIER_STEROWANIE) && k->obiekt == 0 && (k->a & ~STREFY_BITY) == 0 &&
               w(k->b, 0, 1) && w(k->c, 0, 1) && (k->c == 1 || k->a == 0) && (k->d & ~STREFY_BITY) == 0 && (k->e & ~k->d) == 0;
    case C1_KOM_STREFA_NAZWA: {
        char t[C1_STREFA_NAZWA_MAKS];
        const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e };
        memcpy(t, p, sizeof t);
        return (kier == C1_KIER_OD_NADZORCY || kier == C1_KIER_STEROWANIE || kier == C1_KIER_DO_NADZORCY) &&
               strefa(k->obiekt) && c1_strefa_nazwa_dobra(t);
    }
    case C1_KOM_STREFA_TRWALOSC:
        return kier == C1_KIER_DO_NADZORCY && strefa(k->obiekt) && w(k->a, C1_JEDNORAZOWA, C1_STALA) && zera(k, 1);
    case C1_KOM_STREFY_GRAFIKA:
        return (kier == C1_KIER_OD_NADZORCY || kier == C1_KIER_STEROWANIE) && k->obiekt == 0 &&
               (k->a & ~STREFY_BITY) == 0 && (k->b & ~STREFY_BITY) == 0 && (k->c & ~STREFY_BITY) == 0 &&
               (k->d & ~STREFY_BITY) == 0 && k->e == 0;
    case C1_KOM_STREFA_GRAFIKA: /* b: which switch (0.13.5 step 2: the microphone) */
        return kier == C1_KIER_DO_NADZORCY && strefa(k->obiekt) && w(k->a, 0, 1) &&
               w(k->b, C1_PRZEL_GRAFIKA, C1_PRZEL_POBRANE) && zera(k, 2);
    case C1_KOM_STREFA_WYCZYSC:
        return kier == C1_KIER_DO_NADZORCY && strefa(k->obiekt) && zera(k, 0);
    case C1_KOM_STREFA_WYCZYSZCZONO:
        return kier == C1_KIER_OD_NADZORCY && strefa(k->obiekt) && w(k->a, 0, C1_STREFA_WYCZ_MAKS) &&
               w(k->b, 0, (int32_t)C1_STREFA_DYSK_KAWALKI) && zera(k, 2);
    case C1_KOM_SKARB_WYCZYSC:
        return kier == C1_KIER_STEROWANIE && k->obiekt == 0 && c1_profil_strefy(k->a) && zera(k, 1);
    case C1_KOM_SKARB_WYCZYSZCZONO:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && c1_profil_strefy(k->a) &&
               w(k->b, C1_MAG_WYNIK_MIN, 0) && w(k->c, 0, (int32_t)C1_STREFA_DYSK_KAWALKI) && zera(k, 3);
    default:
        return 0;
    }
}

static int polaczenie(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_STREFA_POLACZENIA_MAKS;
}

/* What the VMM asks for its whole zone, not for a connection: obiekt 0. */
static int calej_strefy(int32_t co)
{
    return co == C1_STREFA_DNS || co == C1_STREFA_FILMY || co == C1_STREFA_LACZNIK;
}

/* nadzorca ↔ a zone's VMM; 0 also for a type of another group. */
int c1_kom_sprawdz_strefa(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_STREFA_POLACZ:
        if (calej_strefy(k->c))
            return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && k->a == 0 && k->b == 0 && zera(k, 3);
        if (k->c == C1_STREFA_UDP) /* 0.14.0 step 4 (ADR 0071): a UDP flow of the zone */
            return kier == C1_KIER_DO_NADZORCY && k->obiekt >= 1 && k->obiekt <= C1_STREFA_UDP_MAKS &&
                   c1_siec_serwer_dobry((uint32_t)k->a) && w(k->b, 1, 65535) && zera(k, 3);
        return kier == C1_KIER_DO_NADZORCY && polaczenie(k->obiekt) &&
               ((k->c == C1_STREFA_TCP && c1_siec_serwer_dobry((uint32_t)k->a) && w(k->b, 1, 65535)) ||
                (k->c == C1_STREFA_POBRANE && k->a == 0 && k->b == 0)) && zera(k, 3);
    case C1_KOM_STREFA_GNIAZDO:
        return kier == C1_KIER_OD_NADZORCY && w(k->a, C1_STREFA_TCP, C1_STREFA_LACZNIK) &&
               (calej_strefy(k->a) ? k->obiekt == 0 : polaczenie(k->obiekt)) && zera(k, 1);
    case C1_KOM_STREFA_ODMOWA: /* b: what was asked (0.14.0 step 4) */
        return kier == C1_KIER_OD_NADZORCY && w(k->b, C1_STREFA_TCP, C1_STREFA_LACZNIK) &&
               (calej_strefy(k->b) ? k->obiekt == 0 : polaczenie(k->obiekt)) && w(k->a, 1, C1_STREFA_ODM_MAKS) && zera(k, 2);
    case C1_KOM_STREFA_PAMIEC: /* 0.10.1 step 2: a hint only — nadzorca trusts no number of it (ADR 0044 T3) */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_STREFA_PAMIEC_MAKS) &&
               w(k->b, -1, C1_STREFA_PAMIEC_MAKS) && w(k->c, 0, C1_STREFA_PAMIEC_MAKS) &&
               w(k->d, 0, C1_STREFA_PAMIEC_MAKS) && w(k->e, 0, INT32_MAX);
    case C1_KOM_STREFA_BALON:
        return (kier == C1_KIER_OD_NADZORCY || kier == C1_KIER_DO_NADZORCY) && strefa(k->obiekt) &&
               w(k->a, 0, C1_STREFA_PAMIEC_MAKS) && zera(k, 1);
    case C1_KOM_STREFA_ZAMYKA:
    case C1_KOM_STREFA_OBRAZ_W_OKNIE:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_STREFA_ZEGAR: /* 0.30.2 */
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_STREFA_ZAMKNIJ:
        return kier == C1_KIER_OD_NADZORCY && strefa(k->obiekt) && zera(k, 0);
    case C1_KOM_STREFA_FOKUS:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_STREFY_MAKS) && zera(k, 1);
    case C1_KOM_STREFA_PRZYDZIAL:
        return kier == C1_KIER_OD_NADZORCY && strefa(k->obiekt) && w(k->a, 0, C1_STREFA_PAMIEC_MAKS) &&
               w(k->b, 0, C1_STREFA_PAMIEC_MAKS) && w(k->c, 0, 1) && zera(k, 3);
    case C1_KOM_STREFA_PROCESOR: /* 0.25.1: the VMM's numbers (a hint only: nadzorca passes them on, decides nothing) */
        if (kier == C1_KIER_DO_NADZORCY)
            return k->obiekt == 0 && w(k->a, 1, C1_STREFA_PROC_MAKS) && w(k->b, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
                   w(k->c, 0, C1_STREFA_PROC_LICZBA_MAKS) && w(k->d, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
                   w(k->e, k->d, C1_STREFA_PROC_LICZBA_MAKS);
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && strefa((uint32_t)k->a) &&
               w(k->b, 1, C1_STREFA_PROC_MAKS) && w(k->c, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
               w(k->d, 0, C1_STREFA_PROC_LICZBA_MAKS) && zera(k, 4);
    case C1_KOM_STREFA_KARTA: /* 0.25.5: numbers only (nadzorca passes them on to Zasoby, decides nothing) */
        if (kier == C1_KIER_DO_NADZORCY)
            return k->obiekt == 0 && w(k->a, 0, C1_STREFA_PROC_LICZBA_MAKS) && w(k->b, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
                   w(k->c, 0, C1_STREFA_PROC_LICZBA_MAKS) && w(k->d, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
                   w(k->e, 0, C1_STREFA_KARTA_FL_MOST | C1_STREFA_KARTA_FL_PADL);
        return kier == C1_KIER_OD_NADZORCY && strefa(k->obiekt) && w(k->a, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
               w(k->b, 0, C1_STREFA_PROC_LICZBA_MAKS) && w(k->c, 0, C1_STREFA_PROC_LICZBA_MAKS) &&
               w(k->d, 0, C1_STREFA_PROC_LICZBA_MAKS) && w(k->e, 0, C1_STREFA_KARTA_FL_MAKS);
    case C1_KOM_MALO_PAMIECI:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_PAMIEC_MAKS_MIB) && k->b > 0 &&
               (k->b & ~((1 << C1_STREFY_MAKS) - 1)) == 0 && zera(k, 2);
    default:
        return sesje(k, kier);
    }
}
