/* C1 — checking the messages of sound (0.12.0 step 1, ADR 0054; 0.13.5: the microphone, ADR 0065; the split: c1_kom_wew.h): nadzorca → the sound service
 * (the card's nodes, a new client, no card), a client ↔ the service (its one stream, the volume, the state), nadzorca →
 * gui (its channel to the service), the test program's request for one. The client's own rights (may it steer?) and the
 * state of its stream the service checks (c1_dzwiek.h). */
#include "c1_kom_wew.h"

#include "c1_dzwiek.h"
#include "c1_korektor.h"
#include "c1_uslugi.h"

/* DZWIEK_KOREKTOR and its STAN (0.12.3 step 2): an output that exists, ten bands within ±12 dB, nothing in the unused
 * bytes */
static int korektor(const struct c1_komunikat *k)
{
    int32_t pola[3] = { k->b, k->c, k->d };
    int8_t pasma[C1_KOR_PASMA_N];
    return w(k->a, C1_DZW_WYJSCIE_GLOSNIKI, C1_DZW_WYJSCIE_MAKS) && c1_kor_z_pol(pola, pasma) == 0 && k->e == 0;
}

/* DZWIEK_SCENA and its STAN (0.12.3 step 3): an output that exists (step 4: or its "Własna", + C1_DZW_SCENA_WLASNA), on
 * 0/1, every band in its ranges */
static int scena(const struct c1_komunikat *k)
{
    int32_t pola[4] = { k->b, k->c, k->d, k->e };
    struct c1_prz_scena s;
    return (w(k->a, C1_DZW_WYJSCIE_GLOSNIKI, C1_DZW_WYJSCIE_MAKS) ||
            w(k->a, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_GLOSNIKI, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_MAKS)) &&
           c1_prz_z_pol(pola, &s) == 0;
}

/* DZWIEK_MIKROFON (0.13.5 step 1, ADR 0065): each "what" with its own fields, the rest 0. Who may ask what — the service
 * (the client's row). */
static int mikrofon(const struct c1_komunikat *k)
{
    switch (k->a) {
    case C1_DZW_MIK_USTAW:
        return w(k->b, 0, C1_DZW_GLOSNOSC_MAKS) && w(k->c, 0, 1) && zera(k, 3);
    case C1_DZW_MIK_POZIOM:
    case C1_DZW_MIK_WSTRZYMAJ:
    case C1_DZW_MIK_TESTOWY:
        return w(k->b, 0, 1) && zera(k, 2);
    case C1_DZW_MIK_SESJA:
        return w(k->b, 1, C1_STREFY_MAKS) && w(k->c, 0, 1) && zera(k, 3);
    default:
        return 0;
    }
}

static int do_dzwieku(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_DZWIEK_OTWORZ: /* a: the ring's format (0.12.3); b: plays / hears (0.13.5); c: the rate (0.30.0) */
        return w(k->a, 0, C1_DZW_FORMAT_MAKS) && w(k->b, C1_DZW_KIER_GRA, C1_DZW_KIER_WYJSCIE) &&
               (k->b != C1_DZW_KIER_WYJSCIE || k->a == C1_DZW_FORMAT_F32) &&
               (k->c == 0 || (k->b == C1_DZW_KIER_GRA && c1_dzw_czestotliwosc(k->c))) && zera(k, 3);
    case C1_KOM_DZWIEK_ZAPISANO:
        return w(k->a, 1, (int32_t)C1_DZW_PIERSCIEN_MAKS) && zera(k, 1);
    case C1_KOM_DZWIEK_TEST:
        return w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_DZWIEK_ZAMKNIJ: /* the microphone stops at once: nothing of it waits to be played */
        return w(k->a, C1_DZW_PO_ODEGRANIU, C1_DZW_OD_RAZU) && w(k->b, C1_DZW_KIER_GRA, C1_DZW_KIER_WYJSCIE) &&
               (k->b == C1_DZW_KIER_GRA || k->a == C1_DZW_OD_RAZU) && zera(k, 2);
    case C1_KOM_DZWIEK_MIKROFON:
        return mikrofon(k);
    case C1_KOM_DZWIEK_GLOSNOSC: /* d: a session (step 3) — then not an output */
        return w(k->a, 0, C1_DZW_GLOSNOSC_MAKS) && w(k->b, 0, 1) && w(k->c, C1_DZW_WYJSCIE_BRAK, C1_DZW_WYJSCIE_GRA_MAKS) &&
               w(k->d, 0, C1_STREFY_MAKS) && (k->d == 0 || k->c == C1_DZW_WYJSCIE_BRAK) && k->e == 0;
    case C1_KOM_DZWIEK_KOREKTOR:
        return korektor(k);
    case C1_KOM_DZWIEK_SCENA:
        return scena(k);
    default:
        return 0;
    }
}

static int od_dzwieku(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_DZWIEK_STAN: { /* the output only with the card; e: the microphone (0.13.5) */
        struct c1_dzw_mik mik;
        return w(k->a, C1_DZW_KARTA_SZUKA, C1_DZW_KARTA_MAKS) && w(k->b, 0, C1_DZW_GLOSNOSC_MAKS) && w(k->c, 0, 1) &&
               (k->a == C1_DZW_KARTA_JEST ? w(k->d, C1_DZW_WYJSCIE_GLOSNIKI, C1_DZW_WYJSCIE_GRA_MAKS)
                                          : k->d == C1_DZW_WYJSCIE_BRAK) &&
               c1_dzw_mik_z_pola(k->e, &mik) == 0;
    }
    case C1_KOM_DZWIEK_NAGRANO: /* 0.13.5: nothing new when it hears no more */
        return w(k->a, 0, k->b ? 0 : (int32_t)C1_DZW_PIERSCIEN) && w(k->b, 0, 1) && w(k->c, 0, 100) && zera(k, 3);
    case C1_KOM_DZWIEK_ODTWORZONO: /* nothing taken only when the stream ends; c, d: how the card plays it (0.30.0) */
        return w(k->a, k->b ? 0 : 1, (int32_t)C1_DZW_PIERSCIEN_MAKS) && w(k->b, 0, 1) &&
               (k->c == 0 ? k->d == 0 : c1_dzw_czestotliwosc(k->c) && w(k->d, 0, C1_DZW_HZ_POWOD_MAKS)) && k->e == 0;
    case C1_KOM_DZWIEK_SESJA: /* step 3; e: its microphone (0.13.5 step 2) */
        return w(k->a, 1, C1_STREFY_MAKS) && w(k->b, 0, 1) && w(k->c, 0, C1_DZW_GLOSNOSC_MAKS) && w(k->d, 0, 1) &&
               w(k->e, 0, C1_DZW_SES_SLUCHA | C1_DZW_SES_MIK_WYCISZONY);
    case C1_KOM_DZWIEK_KOREKTOR: /* 0.13.5: its state, the same fields */
        return korektor(k);
    case C1_KOM_DZWIEK_SCENA:
        return scena(k);
    default:
        return 0;
    }
}

static int sterowanie(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_DZWIEK_KARTA: /* the controls are the card's, not a device's: c = 0 */
        return w(k->a, C1_DZW_WEZEL_ODTWARZANIE, C1_DZW_WEZEL_MAKS) && w(k->b, 0, C1_DZW_KARTA_NR_MAKS) &&
               (k->a != C1_DZW_WEZEL_KONTROLKI ? w(k->c, 0, C1_DZW_KARTA_NR_MAKS) : k->c == 0) && zera(k, 3);
    case C1_KOM_DZWIEK_KLIENT: /* c: the zone of a client STREFA (step 3), d: it may hear (0.13.5 step 2), else 0 */
        return w(k->a, 1, C1_DZW_KLIENCI_MAKS) && w(k->b, 0, 65535) &&
               (k->a == C1_DZW_KLIENT_STREFA ? w(k->c, 1, C1_STREFY_MAKS) && w(k->d, 0, 1) : k->c == 0 && k->d == 0) &&
               k->e == 0;
    case C1_KOM_DZWIEK_BEZ_KARTY:
        return zera(k, 0);
    default:
        return 0;
    }
}

int c1_kom_sprawdz_dzwiek(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    switch (k->typ) {
    case C1_KOM_DZWIEK_KARTA:
    case C1_KOM_DZWIEK_KLIENT:
    case C1_KOM_DZWIEK_BEZ_KARTY:
        return kier == C1_KIER_STEROWANIE && sterowanie(k);
    case C1_KOM_DZWIEK_KOREKTOR: /* both ways of the client's channel (0.13.5, ADR 0065): the setting and its state */
    case C1_KOM_DZWIEK_SCENA:
        return (kier == C1_KIER_DO_DZWIEKU && do_dzwieku(k)) || (kier == C1_KIER_OD_DZWIEKU && od_dzwieku(k));
    case C1_KOM_DZWIEK_OTWORZ:
    case C1_KOM_DZWIEK_ZAPISANO:
    case C1_KOM_DZWIEK_ZAMKNIJ:
    case C1_KOM_DZWIEK_GLOSNOSC:
    case C1_KOM_DZWIEK_MIKROFON:
    case C1_KOM_DZWIEK_TEST:
        return kier == C1_KIER_DO_DZWIEKU && do_dzwieku(k);
    case C1_KOM_DZWIEK_STAN:
    case C1_KOM_DZWIEK_ODTWORZONO:
    case C1_KOM_DZWIEK_SESJA:
    case C1_KOM_DZWIEK_NAGRANO:
        return kier == C1_KIER_OD_DZWIEKU && od_dzwieku(k);
    case C1_KOM_DZWIEK_KANAL:
        return kier == C1_KIER_OD_NADZORCY && zera(k, 0);
    case C1_KOM_DZWIEK_OBUDZ: /* the service → nadzorca; a: only once the codec slept */
        return kier == C1_KIER_DO_NADZORCY && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_TEST_DZWIEK: /* 0.13.5: a = 0 itself, or a row to be (b: a zone that may hear the microphone) */
        return kier == C1_KIER_DO_NADZORCY && w(k->a, 0, C1_DZW_KLIENCI_MAKS) && w(k->b, 0, 1) &&
               (k->b == 0 || k->a == C1_DZW_KLIENT_STREFA) && zera(k, 2);
    default:
        return 0;
    }
}
