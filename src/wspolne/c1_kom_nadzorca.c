/* C1 — checking messages to and from nadzorca: its control channels, the installer, gui, the test program, Zasoby,
 * Ustawienia (the split: c1_kom_wew.h). */
#include "c1_kom_wew.h"
#include "c1_mapa.h"

#include "c1_bat_arch.h"
#include "c1_energia.h"
#include "c1_jezyk.h"
#include "c1_posrednik.h"
#include "c1_siec.h"
#include "c1_siec_pomiar.h"
#include "c1_tpm.h"
#include "c1_urz_wejscia.h"
#include "c1_uslugi.h"

/* C1_KOM_BATERIA_HIST: at least one sample, each 0..100 (+ mains bit), 0xFF only after the last one,
 * none beyond the end of the history. */
static int probki_baterii(const struct c1_komunikat *k)
{
    int i, koniec = 0;
    for (i = 0; i < C1_BAT_HIST_W_KOM; i++) {
        unsigned v = c1_bat_probka(k, i);
        if (v == C1_BAT_BRAK_PROBKI) {
            if (i == 0)
                return 0;
            koniec = 1;
            continue;
        }
        if (koniec || (v & ~(unsigned)C1_BAT_ZASILACZ) > 100 || k->obiekt + (uint32_t)i >= C1_BAT_HIST_MAKS)
            return 0;
    }
    return 1;
}

/* rola + aplikacja + uid, as in KLIENT and TEST_POLACZ. */
static int klient(const struct c1_komunikat *k)
{
    if (k->obiekt != 0 || !w(k->a, 1, C1_ROLA_MAKS) || !w(k->c, 0, 65535) || !zera(k, 3))
        return 0;
    if (k->a == C1_ROLA_APLIKACJA)
        return w(k->b, 1, C1_APL_MAKS);
    if (k->a == C1_ROLA_STREFA)
        return w(k->b, 1, C1_STREFY_MAKS);
    return k->b == 0;
}

/* SKLEP_STAN (0.14.0 step 2a): an application in the Sklep. */
/* The Sklep's state for its window and Ustawienia: SKLEP_STAN, SKLEP_WERSJA (0.25.0, ADR 0094: an application's own
 * versions, installed and in the catalog), SKLEP_KATALOG. */
static int sklep(const struct c1_komunikat *k)
{
    if (k->obiekt != 0)
        return 0;
    if (k->typ == C1_KOM_SKLEP_KATALOG)
        return w(k->a, 0, C1_SKLEP_KAT_MAKS) && w(k->b, 0, 1) && zera(k, 2);
    if (k->typ == C1_KOM_SKLEP_WERSJA)
        return c1_strefa_ze_sklepu(k->a) && w(k->b, 0, 0xffffff) && w(k->c, 0, 0xffffff) && zera(k, 3);
    return c1_strefa_ze_sklepu(k->a) && w(k->b, 0, C1_SKLEP_STAN_MAKS) && k->b != 1 /* 0.14.6: no waiting */ &&
           w(k->c, 0, 1024) && w(k->d, 0, k->b == C1_SKLEP_POBIERA ? 100 : 0) && w(k->e, 0, C1_SKLEP_BL_MAKS);
}

/* Flags only from `maska` (INST_ZADANIE c of the network modes). */
static int flagi_z(int32_t c, int32_t maska)
{
    return c >= 0 && (c & ~maska) == 0;
}

/* INST_ZADANIE c: 0.10.5 a test of a network update (C1_INST_SIEC_TEST; 0.14.6 ZAINSTALUJ also C1_INST_SIEC_TERAZ; 0.22.0
 * step 4 the Beta branch, C1_INST_SIEC_BETA); 0.13.0 step 3 the report's bytes; 0.14.8 step 1 the disks of the map. */
static int inst_c(const struct c1_komunikat *k)
{
    int32_t siec = C1_INST_SIEC_TEST | C1_INST_SIEC_BETA;
    return k->a == C1_INST_RAPORT ? w(k->c, 1, C1_RAPORT_BAJTY)
           : k->a == C1_INST_MAPA ? w(k->c, 1, C1_INST_DYSKI_MAKS)
           : k->a == C1_INST_OBOK ? k->c >= 1 /* 0.14.8 step 2: where the free space begins, MiB (never at 0) */
           : k->a == C1_INST_SIEC_ZAINSTALUJ                     ? flagi_z(k->c, siec | C1_INST_SIEC_TERAZ)
           : k->a >= C1_INST_SIEC_STAN && k->a <= C1_INST_SIEC_SKLEP ? flagi_z(k->c, siec)
                                                                     : k->c == 0;
}

/* What the network update found: INST_SIEC — versions and flags; INST_CZAS (0.31.0) — the HTTPS server's time. */
static int inst_siec(const struct c1_komunikat *k)
{
    uint64_t t = c1_kom_u64(k->a, k->b);
    if (k->typ == C1_KOM_INST_CZAS)
        return k->obiekt == 0 && t >= C1_HTTPS_CZAS_MIN && t <= C1_HTTPS_CZAS_MAKS && zera(k, 2);
    return k->obiekt == 0 && w(k->a, 1, C1_INST_WERSJA - 1) && w(k->b, 0, C1_INST_WERSJA - 1) &&
           w(k->c, 0, C1_INST_WERSJA - 1) && w(k->d, 0, C1_SIEC_FL_MAKS) && w(k->e, 0, C1_INST_WERSJA - 1);
}

/* INST_START: a disk from the list; 0.13.0 step 4: the report — no disk; 0.14.8 step 2: OBOK — where (MiB) and the
 * switch of D1, USUN. */
static int inst_start(const struct c1_komunikat *k)
{
    int dysk = k->obiekt >= 1 && k->obiekt <= C1_INST_DYSKI_MAKS;
    if (dysk && k->a == C1_INST_OBOK)
        return k->b >= 1 && w(k->c, 0, 1) && k->d == 0 && k->e == 0;
    return zera(k, 1) && ((dysk && (w(k->a, C1_INST_INSTALUJ, C1_INST_AKTUALIZUJ) || k->a == C1_INST_USUN)) ||
                          (k->obiekt == 0 && k->a == C1_INST_RAPORT));
}

/* INST_WYNIK c: a new slot 0/1; 0.13.0 step 4 — the report: its file 0..9. */
static int inst_wynik(const struct c1_komunikat *k)
{
    return k->obiekt == 0 && w(k->a, C1_INST_BLAD_MIN, 0) &&
           (w(k->b, C1_INST_INSTALUJ, C1_INST_AKTUALIZUJ) || k->b == C1_INST_RAPORT || w(k->b, C1_INST_OBOK, C1_INST_USUN)) &&
           w(k->c, 0, k->b == C1_INST_RAPORT ? 9 : 1) && (k->a == 0 || k->c == 0) &&
           (k->a == 0 && (k->b == C1_INST_INSTALUJ || k->b == C1_INST_OBOK) ? w(k->d, C1_WPIS_NIC, C1_WPIS_BRAK) : k->d == 0) &&
           k->e == 0;
}

/* What the window learns about one disk of its list: INST_DYSK, INST_AB (0.7.0) and the map — INST_MAPA, INST_CZESC
 * (0.14.8 step 1): a disk's table and its segments (c1_mapa.h). */
static int inst_dysk(const struct c1_komunikat *k)
{
    if (k->obiekt < 1 || k->obiekt > C1_INST_DYSKI_MAKS)
        return 0;
    switch (k->typ) {
    case C1_KOM_INST_DYSK:
        return k->a >= 0 && w(k->b, C1_DYSK_SATA, C1_DYSK_INNY) &&
               (w(k->c, 0, 1) || w(k->c, C1_INST_WERSJA + 1, 2 * C1_INST_WERSJA - 1)) && (k->d == 512 || k->d == 4096) &&
               w(k->e, 0, 1);
    case C1_KOM_INST_AB:
        return w(k->a, 1, C1_INST_WERSJA - 1) && w(k->b, 0, C1_INST_WERSJA - 1) && w(k->c, 1, 2) &&
               w(k->d, 0, C1_AB_FL_NOWY | C1_AB_FL_NIEUDANA) && w(k->e, 0, 1);
    case C1_KOM_INST_MAPA:
        return w(k->a, C1_MAPA_NIEZNANA, C1_MAPA_STAN_MAKS) && w(k->b, 0, k->a == C1_MAPA_GPT ? (int32_t)C1_MAPA_CZESCI : 0) &&
               w(k->c, 0, k->a == C1_MAPA_GPT ? (int32_t)C1_MAPA_FL_MAKS : 0) && zera(k, 3);
    default: /* C1_KOM_INST_CZESC */
        return w(k->a, C1_CZ_WOLNE, C1_CZ_RODZAJ_MAKS) && k->b >= 0 && k->c >= 0 &&
               w(k->d, 0, k->a == C1_CZ_WINDOWS ? (int32_t)C1_CZ_FL_MAKS : 0) &&
               w(k->e, k->a == C1_CZ_WOLNE ? 0 : 1, k->a == C1_CZ_WOLNE ? 0 : 255);
    }
}

/* C1_KOM_OCHRONA: the state of the TPM to gui and Ustawienia; "To moje dane" from gui; a generation from the test program
 * (never 0). */
static int ochrona(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    if (kier == C1_KIER_OD_NADZORCY && k->a == C1_OCHR_RATUNEK)
        return w(k->b, 0, C1_INST_WERSJA - 1) && w(k->c, 0, C1_INST_WERSJA - 1) && w(k->d, C1_RAP_NIC, C1_RAP_MAKS) &&
               (k->d == C1_RAP_ZAPISANY ? w(k->e, 0, 9) : k->d == C1_RAP_BLAD ? w(k->e, C1_INST_BLAD_MIN, -1) : k->e == 0);
    if (kier == C1_KIER_OD_NADZORCY && k->a == C1_OCHR_USB)
        return w(k->c, 0, 32) && (k->c == 0 ? k->b == 0 : (w(k->b, 1, C1_URZ_MAKS) &&
                (!(k->b & C1_URZ_KARTA_SIECI) || k->b == C1_URZ_KARTA_SIECI))) && w(k->d, 0, C1_OCHR_PYTANIE_MAKS) &&
               k->e == 0;
    if (kier == C1_KIER_OD_NADZORCY)
        return k->a == C1_OCHR_STAN && w(k->b, C1_TPM_BRAK, C1_TPM_ZAJETY) && w(k->c, 0, C1_OCHR_FL_MAKS) &&
               w(k->d, 0, C1_GEN_MAKS) && k->e == 0;
    return kier == C1_KIER_DO_NADZORCY &&
           ((w(k->a, C1_OCHR_NORMALNIE, C1_OCHR_RAPORT) && zera(k, 1)) || (k->a == C1_OCHR_MOJE_DANE && zera(k, 1)) ||
            (k->a == C1_OCHR_TEST && w(k->b, 1, C1_GEN_MAKS) && zera(k, 2)) ||
            (k->a == C1_OCHR_USB_ZGODA && w(k->b, 0, 1) && w(k->c, 0, C1_OCHR_PYTANIE_MAKS) && zera(k, 3)));
}

/* What only nadzorca tells ekran, on its control channel. */
static int dla_ekranu(const struct c1_komunikat *k)
{
    if (k->obiekt != 0)
        return 0;
    if (k->typ == C1_KOM_PODSWIETLENIE) /* ADR 0092 */
        return w(k->a, 1, C1_PODSW_MAKS) && w(k->b, 0, k->a) && zera(k, 2);
    if (k->typ == C1_KOM_KLATKI_STREF) /* ADR 0096 */
        return (k->a == 0 || w(k->a, C1_KLATKI_MIN, C1_HZ_MAKS)) && zera(k, 1);
    return w(k->a, 0, 1) && zera(k, 1); /* C1_KOM_WYLACZANIE */
}

/* SKARB_KLIENT: whose objects (a), the client's UID (b), its limit of memory (c, d), the image channel (e). */
static int skarb_klient(const struct c1_komunikat *k)
{
    return k->obiekt == 0 &&
           (w(k->a, 1, C1_PROFIL_MAKS) || k->a == C1_WL_SYSTEM || k->a == C1_WL_POBRANIA || k->a == C1_WL_DO_STREF) &&
           w(k->b, 0, 65535) && w(k->c, 0, 1) && w(k->d, 0, k->c ? C1_PAMIEC_MAKS_MIB : 0) &&
           (k->e == 0 || (k->e == C1_SKARB_KL_OBRAZ && c1_profil_strefy(k->a) && k->b == 0));
}

/* 0.28.0 (ADR 0100): the language and the theme, both ways on ekran's control channel */
static int jezyk(const struct c1_komunikat *k)
{
    return k->obiekt == 0 && w(k->a, 0, C1_JEZYK_MAKS) && w(k->b, 0, 1) && zera(k, 2);
}

/* Messages of nadzorca's control channels and the installer (Instalator, Ustawienia → Aktualizacje ↔ nadzorca ↔ instalator); 0 also for a type of another group. */
int c1_kom_sprawdz_sterowanie(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_KLIENT:
        return kier == C1_KIER_STEROWANIE && klient(k);
    case C1_KOM_SKARB_KLIENT:
        return kier == C1_KIER_STEROWANIE && skarb_klient(k);
    case C1_KOM_JEZYK:
        return (kier == C1_KIER_STEROWANIE || kier == C1_KIER_DO_NADZORCY) && jezyk(k);
    case C1_KOM_PODSWIETLENIE:
    case C1_KOM_KLATKI_STREF:
    case C1_KOM_WYLACZANIE:
        return kier == C1_KIER_STEROWANIE && dla_ekranu(k);
    case C1_KOM_SKARB_ZWOLNIJ:
        return kier == C1_KIER_STEROWANIE && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_POWIEKSZONO:
        return kier == C1_KIER_STEROWANIE && k->obiekt == 0 && (k->a == 0 || k->a == C1_SKARB_ARG || k->a == C1_SKARB_IO) &&
               zera(k, 1);
    case C1_KOM_ZEGAR_PRZESUNIETY: {
        int64_t skok = (int64_t)c1_kom_u64(k->a, k->b);
        return kier == C1_KIER_STEROWANIE && k->obiekt == 0 && skok >= -C1_ZEGAR_SKOK_MAKS &&
               skok <= C1_ZEGAR_SKOK_MAKS && zera(k, 2);
    }
    case C1_KOM_INST_ZADANIE:
        return kier == C1_KIER_STEROWANIE && k->obiekt == 0 && w(k->a, C1_INST_INSTALUJ, C1_INST_TRYB_MAKS) &&
               (k->b == 512 || k->b == 4096) && inst_c(k) && zera(k, 3);
    case C1_KOM_AKT_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_INST_WERSJA - 1) &&
               w(k->b, 0, C1_INST_WERSJA - 1) && w(k->c, 0, C1_INST_WERSJA - 1) && w(k->d, 0, C1_INST_WERSJA - 1) &&
               w(k->e, 0, C1_AKT_FL_MAKS);
    case C1_KOM_AKT_ETAP:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_AKT_E_MAKS) && w(k->b, 0, 100) &&
               w(k->c, 0, C1_AKT_W_MAKS) && k->d >= 0 && w(k->e, C1_INST_BLAD_MIN, 0);
    case C1_KOM_AKT_OPIS:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_OGL_MAKS_BAJTOW) && zera(k, 1);
    case C1_KOM_AKT_PROSBA:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_AKT_P_MAKS) && zera(k, 1);
    case C1_KOM_INST_SIEC:
    case C1_KOM_INST_CZAS:
        return kier == C1_KIER_DO_NADZORCY && inst_siec(k);
    case C1_KOM_INST_DYSKI:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_INST_START:
        return kier == C1_KIER_DO_NADZORCY && inst_start(k);
    case C1_KOM_INST_ETAP:
    case C1_KOM_INST_POSTEP:
        return kier == (k->typ == C1_KOM_INST_ETAP ? C1_KIER_DO_NADZORCY : C1_KIER_OD_NADZORCY) && k->obiekt == 0 &&
               w(k->a, 0, 100) && w(k->b, 1, C1_INST_ETAP_MAKS) && zera(k, 2);
    case C1_KOM_INST_GOTOWE:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, C1_INST_BLAD_MIN, 0) && w(k->b, 0, 9) &&
               (k->a == 0 || k->b == 0) && zera(k, 2); /* b: a new slot 0/1; the report's file 0..9 (0.13.0 step 3) */
    case C1_KOM_INST_WYNIK:
        return kier == C1_KIER_OD_NADZORCY && inst_wynik(k);
    case C1_KOM_INST_DYSK:
    case C1_KOM_INST_AB:
    case C1_KOM_INST_MAPA:
    case C1_KOM_INST_CZESC:
        return kier == C1_KIER_OD_NADZORCY && inst_dysk(k);
    case C1_KOM_SB_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, C1_SB_WYL, C1_SB_NIEZNANY) &&
               w(k->b, C1_SBK_BRAK, C1_SBK_CZEKA) && w(k->c, 0, 1) && w(k->d, C1_SBP_NIC, C1_SBP_BLAD) && k->e == 0;
    case C1_KOM_SB_KLUCZ:
    case C1_KOM_OTWORZ_AKTUALIZACJE: case C1_KOM_POWITANIE_DYSK: /* 0.28.5 */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_OCHRONA: /* 0.13.0 step 2 (ADR 0057) */
        return ochrona(k, kier);
    case C1_KOM_AB_NIEUDANA:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_INST_WERSJA - 1) &&
               w(k->b, 0, C1_INST_WERSJA - 1) && zera(k, 2);
    case C1_KOM_INST_LISTA:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_INST_DYSKI_MAKS) && w(k->b, 0, 2) &&
               w(k->c, 0, C1_INST_WERSJA - 1) && w(k->d, 0, 1) && (k->c != 0 || k->d == 0) && w(k->e, 0, k->a == 0);
    case C1_KOM_INST_ZMIANA: /* 0.28.0 */
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    default:
        return 0;
    }
}

/* What Pliki are to show (URUCHOM b, c; PLIKI_POKAZ a, b): Kosz without an entry, a name to change only with one. */
static int miejsce_plikow(int32_t wpis_, int32_t co)
{
    return co == C1_PLIKI_MIEJSCE || (co == C1_PLIKI_KOSZ && wpis_ == 0) || (co == C1_PLIKI_NAZWA && wpis_ != 0);
}

/* Zasoby's numbers once a second (nadzorca → Zasoby). */
static int zasoby(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_ZASOBY_SYSTEM:
        return k->obiekt == 0 && w(k->a, 0, 1000) && w(k->b, 0, C1_PAMIEC_MAKS_MIB) && w(k->c, 1, C1_PAMIEC_MAKS_MIB) &&
               k->b <= k->c && w(k->d, 1, 4096) && k->e >= 0;
    case C1_KOM_ZASOBY_KARTA:
        return k->obiekt == 0 && w(k->a, -1, 1000) && w(k->b, -1, C1_KARTA_MHZ_MAKS) && w(k->c, -1, C1_KARTA_MHZ_MAKS) &&
               w(k->d, -1, C1_MOC_MAKS_MW) && w(k->e, 0, (1 << C1_STREFY_MAKS) - 1);
    case C1_KOM_ZASOBY_SIEC: /* 0.24.0: KiB/s down, up; the link's Mb/s and kind — none exactly when 0 Mb/s */
        return k->obiekt == 0 && w(k->a, 0, C1_SIEC_KIBS_MAKS) && w(k->b, 0, C1_SIEC_KIBS_MAKS) &&
               w(k->c, -1, C1_SIEC_PREDKOSC_MAKS) && w(k->d, 0, C1_SIEC_LACZE_MAKS) &&
               (k->c == 0) == (k->d == C1_SIEC_LACZE_BRAK) && k->e == 0;
    case C1_KOM_ZASOBY_SPRZET: /* 0.24.1: vendor and device of the network card (0 = none); 0.24.2: a = b = 0 */
        return k->obiekt == 0 && k->a == 0 && k->b == 0 && w(k->c, 0, 0xffff) && w(k->d, 0, 0xffff) && w(k->e, 0, C1_SPRZET_SIEC_USB | C1_SPRZET_SIEC_WIFI) &&
               (k->c != 0 || (k->d == 0 && k->e == 0));
    case C1_KOM_ZASOBY_KARTY: /* 0.24.2: one graphics card — its number of how many, vendor, device, revision */
        return k->obiekt == 0 && w(k->e, 1, C1_ZASOBY_KARTY_MAKS) && w(k->a, 0, k->e - 1) && w(k->b, 1, 0xffff) &&
               w(k->c, 0, 0xffff) && w(k->d, 0, 0xff);
    case C1_KOM_ZASOBY_KARTA_INNA: /* 0.24.2: another card's busy ‰ and clocks */
        return k->obiekt == 0 && w(k->a, 1, C1_ZASOBY_KARTY_MAKS - 1) && w(k->b, -1, 1000) &&
               w(k->c, -1, C1_KARTA_MHZ_MAKS) && w(k->d, -1, C1_KARTA_MHZ_MAKS) && k->e == 0;
    case C1_KOM_ZASOBY_KARTA_STAN: /* 0.25.12 (#123): card power state, reason and power/control */
        return k->obiekt == 0 && w(k->a, 0, C1_ZASOBY_KARTY_MAKS - 1) && w(k->b, 0, C1_KARTA_STAN_MAKS) &&
               w(k->c, 0, C1_KARTA_POW_MAKS) && w(k->d, 0, 1) && k->e == 0;
    default: /* C1_KOM_ZASOBY_USLUGA */
        return k->obiekt >= 1 && k->obiekt <= C1_PROFIL_MAKS && w(k->a, 0, 1000) && k->b >= 0 && w(k->c, 0, 1) &&
               zera(k, 3);
    }
}

static int energia_i_bateria(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_ENERGIA_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_PLAN_MAKS) &&
               w(k->b, 1, C1_PLAN_MAKS) && w(k->c, 0, C1_GPU_SEN_MAKS) && w(k->d, 0, C1_ZASOBY_KARTY_MAKS) &&
               w(k->e, 0, C1_ENERGIA_FL_MAKS);
    case C1_KOM_ENERGIA_USTAW:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, C1_ENERGIA_CO_PLAN, C1_ENERGIA_CO_GPU) &&
               w(k->b, 0, k->a == C1_ENERGIA_CO_PLAN ? C1_PLAN_MAKS : C1_GPU_SEN_MAKS) && zera(k, 2);
    case C1_KOM_SIEC_SZUKAJ:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_BATERIA_POMIAR:
        if (kier != C1_KIER_OD_NADZORCY || k->obiekt != 0 || !w(k->a, 0, 1))
            return 0;
        if (k->a == 0)
            return k->b == -1 && k->c == C1_BAT_NIEZNANY && k->d == -1 && k->e == -1;
        return w(k->b, -1, 100) && w(k->c, 0, C1_BAT_STAN_MAKS) && w(k->d, -1, C1_MOC_MAKS_MW) &&
               w(k->e, -1, C1_BAT_MINUT_MAKS);
    case C1_KOM_BATERIA:
        if (kier != C1_KIER_OD_NADZORCY || k->obiekt != 0 || !w(k->a, 0, 1) || !w(k->d, 0, 1) || k->e != 0)
            return 0;
        if (k->a == 0)
            return k->b == -1 && k->c == C1_BAT_NIEZNANY;
        return w(k->b, -1, 100) && w(k->c, C1_BAT_NIEZNANY, C1_BAT_STAN_MAKS);
    default: /* C1_KOM_BATERIA_OKIENKO */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, C1_BOK_ZAMKNIETE, C1_BOK_USTAWIENIA) && zera(k, 1);
    }
}

/* KOMPUTER (0.29.0, ADR 0111): gui asks for the computer, nadzorca says what it sees. */
static int komputer(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (kier == C1_KIER_DO_NADZORCY)
        return k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_KOMP_MIB_MAKS) && w(k->b, 0, C1_KOMP_BITY) &&
           w(k->c, 0, C1_POSR_KARTA_MAKS) && w(k->d, 0, C1_KOMP_DYSKI_MAKS) &&
           (k->d == 0 ? k->e == 0 : w(k->e, 1, C1_KOMP_GB_MAKS));
}

/* Messages of gui, the test program, Zasoby, Ustawienia ↔ nadzorca; 0 also for a type of another group. */
int c1_kom_sprawdz_nadzorca(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_URUCHOM: /* a place (b, c) only for Pliki, the welcome screen (b) only for the Instalator */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_APL_MAKS) &&
               (k->a == C1_APL_PLIKI ? (k->b == 0 || wpis((uint32_t)k->b)) && miejsce_plikow(k->b, k->c)
                                     : w(k->b, 0, k->a == C1_APL_INSTALACJA) && k->c == 0) &&
               zera(k, 3);
    case C1_KOM_POWITANIE:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_POWIT_MAKS) &&
               w(k->b, 0, k->a != C1_POWIT_NIE) && w(k->c, 0, k->a == C1_POWIT_PENDRIVE) && zera(k, 3);
    case C1_KOM_KOMPUTER:
        return komputer(k, kier);
    case C1_KOM_PLIK_OTWORZ:
        return kier == C1_KIER_OD_NADZORCY && wpis_uzytkownika(k->obiekt) && zera(k, 0);
    case C1_KOM_POKAZ_APL:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_APL_MAKS) && zera(k, 1);
    case C1_KOM_PLIKI_POKAZ:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && (k->a == 0 || wpis((uint32_t)k->a)) &&
               miejsce_plikow(k->a, k->b) && zera(k, 2);
    case C1_KOM_WYLACZ:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, 4) && zera(k, 1);
    case C1_KOM_EKRAN_OBRAZ: /* 0.10.9 step 2 (S3) */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && k->a == 1 && zera(k, 1);
    case C1_KOM_TEST_POLACZ:
        return kier == C1_KIER_DO_NADZORCY && klient(k);
    case C1_KOM_TEST_PROBA: /* 0: the sandbox of nadzorca itself (0.29.5) */
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, C1_PROFIL_MAKS) && zera(k, 1);
    case C1_KOM_TEST_SKARB:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_PROFIL_MAKS) && zera(k, 1);
    case C1_KOM_TEST_WYNIK:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, -2, 255) && zera(k, 1);
    case C1_KOM_TEST_OKNO: /* 0.14.8 step 2: to nadzorca; the answer is TEST_GNIAZDO */
    case C1_KOM_TEST_GNIAZDO:
        return kier == (k->typ == C1_KOM_TEST_OKNO ? C1_KIER_DO_NADZORCY : C1_KIER_OD_NADZORCY) && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_ZASOBY_SYSTEM:
    case C1_KOM_ZASOBY_KARTA:
    case C1_KOM_ZASOBY_SIEC:
    case C1_KOM_ZASOBY_SPRZET:
    case C1_KOM_ZASOBY_KARTY:
    case C1_KOM_ZASOBY_KARTA_INNA:
    case C1_KOM_ZASOBY_KARTA_STAN:
    case C1_KOM_ZASOBY_USLUGA:
        return kier == C1_KIER_OD_NADZORCY && zasoby(k);
    case C1_KOM_ENERGIA_STAN:
    case C1_KOM_ENERGIA_USTAW:
    case C1_KOM_SIEC_SZUKAJ:
    case C1_KOM_BATERIA_POMIAR:
    case C1_KOM_BATERIA:
    case C1_KOM_BATERIA_OKIENKO:
        return energia_i_bateria(k, kier);
    case C1_KOM_POKAZ_USTAWIENIA:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_UST_MIEJSCA_MAKS) && zera(k, 1);
    case C1_KOM_USTAWIENIA_MIEJSCE:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_UST_MIEJSCA_MAKS) && zera(k, 1);
    case C1_KOM_SESJA:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, 1) && w(k->b, 0, 1) && zera(k, 2);
    case C1_KOM_URUCHOM_STREFE:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_STREFY_MAKS) &&
               w(k->b, 0, C1_STREFA_TRYB_MAKS) && w(k->c, 0, C1_STREFA_USUN) &&
               (k->c == 0 || (k->b == 0 && c1_strefa_ze_sklepu(k->a))) && w(k->d, 0, k->c == C1_STREFA_USUN) &&
               zera(k, 4);
    case C1_KOM_STREFA_STAN:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_STREFY_MAKS) &&
               w(k->b, 1, C1_STREFA_STAN_MAKS) && zera(k, 2);
    case C1_KOM_SKLEP_STAN:
    case C1_KOM_SKLEP_WERSJA:
    case C1_KOM_SKLEP_KATALOG:
        return kier == C1_KIER_OD_NADZORCY && sklep(k);
    case C1_KOM_BATERIA_ARCH:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 8, 8 + C1_BAT_ARCH_SESJE * 8 + C1_BAT_ARCH_PROBKI) &&
               w(k->b, 0, C1_BAT_ARCH_SESJE) && zera(k, 2);
    case C1_KOM_BATERIA_HIST:
        return kier == C1_KIER_OD_NADZORCY && k->obiekt < C1_BAT_HIST_MAKS && w(k->a, 1, 86400) && probki_baterii(k);
    default:
        return 0;
    }
}
