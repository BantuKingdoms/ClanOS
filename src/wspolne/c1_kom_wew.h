/* C1 — the checking of c1_komunikat, split by channel (0.9.0 step 2): what the parts share. Not for programs: they use
 * c1_komunikat_sprawdz() (c1_komunikat.h). Each c1_kom_sprawdz_<group> answers 1 for a valid message of its group, 0 for
 * an invalid one and for a type of another group; every type belongs to exactly one group (c1_komunikat.c). */
#ifndef C1_KOM_WEW_H
#define C1_KOM_WEW_H

#include "c1_dokument.h"
#include "c1_komunikat.h"

static inline int w(int32_t v, int32_t lo, int32_t hi)
{
    return v >= lo && v <= hi;
}

/* Parameters from index `od` on must all be zero (a=0, b=1, ...). */
static inline int zera(const struct c1_komunikat *k, int od)
{
    const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e };
    int i;
    for (i = od; i < 5; i++)
        if (p[i] != 0)
            return 0;
    return 1;
}

/* A folder or a file of the user; only a file or folder the user made (not the fixed folders). */
static inline int wpis(uint32_t obiekt)
{
    return (obiekt >= 1 && obiekt <= C1_FOLDERY_MAKS) || (obiekt >= C1_DOK_PIERWSZY && obiekt <= C1_DOK_ID_MAKS);
}

static inline int wpis_uzytkownika(uint32_t obiekt)
{
    return obiekt >= C1_DOK_PIERWSZY && obiekt <= C1_DOK_ID_MAKS;
}

/* A size in two fields (c1_kom_u64) of a file that has at least `od` bytes: 1 when in range. */
static inline int rozmiar_pliku(int32_t niskie, int32_t wysokie, uint64_t od)
{
    uint64_t r = c1_kom_u64(niskie, wysokie);
    return r <= C1_DOK_MAKS_BAJTY && r >= od;
}

int c1_kom_sprawdz_ekran(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);      /* c1_kom_ekran.c */
int c1_kom_sprawdz_skarb(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);      /* c1_kom_skarb.c */
int c1_kom_sprawdz_dok(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);        /* c1_kom_skarb.c */
int c1_kom_sprawdz_sterowanie(const struct c1_komunikat *k, enum c1_kanal_kierunek kier); /* c1_kom_nadzorca.c */
int c1_kom_sprawdz_nadzorca(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);   /* c1_kom_nadzorca.c */
int c1_kom_sprawdz_pendrive(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);   /* c1_kom_pliki.c */
int c1_kom_sprawdz_pisarz(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);
int c1_kom_sprawdz_dekoder(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);    /* c1_kom_pliki.c */
int c1_kom_sprawdz_siec(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);       /* c1_kom_siec.c */
int c1_kom_sprawdz_wifi(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);       /* c1_kom_wifi.c */
int c1_kom_sprawdz_strefa(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);     /* c1_kom_strefa.c */
int c1_kom_sprawdz_filmy(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);      /* c1_kom_filmy.c */
int c1_kom_sprawdz_posrednik(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);  /* c1_kom_posrednik.c */
int c1_kom_sprawdz_pobrane(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);    /* c1_kom_pobrane.c */
int c1_kom_sprawdz_dzwiek(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);     /* c1_kom_dzwiek.c */
int c1_kom_sprawdz_muzyka(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);     /* c1_kom_muzyka.c */
int c1_kom_sprawdz_sen(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);        /* c1_kom_sen.c */
int c1_kom_sprawdz_lacznik(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);    /* c1_kom_lacznik.c */
int c1_kom_sprawdz_bluetooth(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);  /* c1_kom_bluetooth.c */
int c1_kom_sprawdz_powiad(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);     /* c1_kom_powiad.c */
int c1_kom_sprawdz_ladowacz(const struct c1_komunikat *k, enum c1_kanal_kierunek kier);   /* c1_kom_ladowacz.c */

#endif
