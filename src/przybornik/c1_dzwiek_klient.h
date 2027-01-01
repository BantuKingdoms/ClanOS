/* C1 przybornik — a client of the sound service (0.12.0 step 2; ADR 0054). gui (the popover "Dźwięk", the volume keys)
 * and Ustawienia (the section Dźwięk) are steering clients (c1_dzwiek.h, C1_DZW_KLIENCI) and share this: the channel
 * from nadzorca (DZWIEK_KANAL; again after the service starts anew), the service's state (DZWIEK_STAN), the volume
 * (DZWIEK_GLOSNOSC), the equalizer (0.12.3 step 2: DZWIEK_KOREKTOR), the scene of Clan Spatial Audio (step 3:
 * DZWIEK_SCENA; step 4: each output's "Własna") and the samples — "Odtwórz próbę" (D3: A — C1's only sounds are
 * samples) and, step 4, "Posłuchaj" of the scene (c1_prz_proba: a noise in one band after another): made here, written
 * into the client's own ring (a sealed memfd) as the service takes it. Sender UID of every message checked
 * (c1_odbierz_komunikat). One stream at a time: a sample. */
#ifndef C1_DZWIEK_KLIENT_H
#define C1_DZWIEK_KLIENT_H

#include <stdint.h>

#include "c1_dzwiek.h"
#include "c1_uslugi.h"

struct c1_dzw_polaczenie {
    const char *tag;                       /* the log's (C1-GUI, C1-USTAWIENIA) */
    int fd;                                /* the channel to the service, -1 */
    int karta, glosnosc, wyciszone, wyjscie; /* the last DZWIEK_STAN (the volume and mute of the output playing now) */
    int16_t *pierscien;                    /* our ring, mapped for writing (NULL: not made yet) */
    int pierscien_fd;
    int gra, zamknieto;                    /* the sample plays; its end was said (ZAMKNIJ) */
    int proba;                             /* which: C1_DZWK_NUTY, C1_DZWK_SCENA_PROBA (step 4) */
    struct c1_prz_proba scena_proba;       /* step 4: "Posłuchaj" */
    uint32_t zapisane, wolne, poz;         /* frames written in all, free in the ring, of the sample written */
    struct c1_dzw_sesja {                  /* step 3: each zone's session, as DZWIEK_SESJA said */
        int gra, glosnosc, wyciszona;
        int mik;                           /* 0.13.5 step 2: C1_DZW_SES_SLUCHA | C1_DZW_SES_MIK_WYCISZONY */
    } sesje[C1_STREFY_MAKS + 1];
    int8_t korektor[C1_DZW_WYJSCIE_MAKS + 1][C1_KOR_PASMA_N]; /* 0.12.3 step 2: each output's bands (KOREKTOR from the service) */
    struct c1_prz_scena scena[C1_DZW_WYJSCIE_MAKS + 1];       /* step 3: each output's scene (SCENA from the service) */
    struct c1_prz_scena wlasna[C1_DZW_WYJSCIE_MAKS + 1];      /* step 4: each output's "Własna" (wlaczona: there is one) */
    struct c1_dzw_mik mik;                 /* 0.13.5: the microphone, as DZWIEK_STAN e said */
    int mik_slucha, mik_poziom;            /* we watch its level (Ustawienia's "Powiedz coś"); the last level (NAGRANO c) */
};
#define C1_DZW_POLACZENIE_START(t)                                                                                    \
    { .tag = (t), .fd = -1, .karta = C1_DZW_KARTA_SZUKA, .glosnosc = C1_DZW_GLOSNOSC_START,                           \
      .wyjscie = C1_DZW_WYJSCIE_BRAK, .pierscien_fd = -1, .mik = { .poziom = C1_DZW_MIK_START } }
enum { C1_DZWK_NUTY = 0, C1_DZWK_SCENA_PROBA = 1 }; /* the samples: "Odtwórz próbę", "Posłuchaj" (step 4) */

/* A new channel from nadzorca (the caller closes `fd`; it is duplicated): the old one and its stream are gone; the
 * sessions as at the start (the new service says which are not). */
void c1_dzwk_kanal(struct c1_dzw_polaczenie *k, int fd);
/* What the service said. Bits of the answer: what changed. */
#define C1_DZWK_STAN 1   /* DZWIEK_STAN (redraw) */
#define C1_DZWK_PROBA 2  /* the sample ended */
#define C1_DZWK_KONIEC 4 /* the channel closed (the service ended: a new one comes from nadzorca) */
#define C1_DZWK_SESJE 8  /* step 3: DZWIEK_SESJA — a session started or stopped playing, its volume, its mute */
#define C1_DZWK_KOREKTOR 16 /* 0.12.3 step 2: DZWIEK_KOREKTOR (its state) — an output's equalizer (changed or not) */
#define C1_DZWK_SCENA 32    /* step 3: DZWIEK_SCENA (its state) — an output's scene or "Własna" (changed or not) */
#define C1_DZWK_GRA 64      /* step 4: the service took frames of the sample (c1_dzwk_proba_pasmo may have moved on) */
#define C1_DZWK_MIKROFON 128 /* 0.13.5: the microphone's state (DZWIEK_STAN e) changed */
#define C1_DZWK_POZIOM 256   /* 0.13.5: a new level of the microphone (NAGRANO), or we hear it no more (mik_slucha 0) */
int c1_dzwk_odbierz(struct c1_dzw_polaczenie *k);
/* The volume and the mute of `wyjscie` (C1_DZW_WYJSCIE_*; BRAK: the one playing now) to the service; of the one playing
 * now: also in our state at once (the service confirms with STAN). */
void c1_dzwk_glosnosc(struct c1_dzw_polaczenie *k, int glosnosc, int wyciszone, int wyjscie);
/* Step 3: the volume and the mute of zone nr's session (DZWIEK_GLOSNOSC d = nr); in our state at once. */
void c1_dzwk_sesja(struct c1_dzw_polaczenie *k, int nr, int glosnosc, int wyciszona);
/* 0.12.3 step 2: the equalizer's bands of `wyjscie` (GLOSNIKI, SLUCHAWKI) to the service; in our state at once. */
void c1_dzwk_korektor(struct c1_dzw_polaczenie *k, int wyjscie, const int8_t pasma[C1_KOR_PASMA_N]);
/* 0.12.3 step 3: the scene of `wyjscie` (GLOSNIKI, SLUCHAWKI) to the service; in our state at once. */
void c1_dzwk_scena(struct c1_dzw_polaczenie *k, int wyjscie, const struct c1_prz_scena *s);
/* Step 4: the "Własna" of `wyjscie` (its places; wlaczona = 1: there is one) to the service; in our state at once. */
void c1_dzwk_scena_wlasna(struct c1_dzw_polaczenie *k, int wyjscie, const struct c1_prz_scena *s);
/* "Odtwórz próbę" (C1_DZWK_NUTY) or, step 4, "Posłuchaj" (C1_DZWK_SCENA_PROBA): 0 started, -1 not (no card, no channel,
 * a sample plays already). */
int c1_dzwk_proba(struct c1_dzw_polaczenie *k, int ktora);
/* Step 4: the band "Posłuchaj" plays now (from the frames the service took), or -1 (another sample, nothing, between). */
int c1_dzwk_proba_pasmo(const struct c1_dzw_polaczenie *k);
/* 0.13.5 (ADR 0065): the microphone's level 0..100 and mute (a steering client); in our state at once. */
void c1_dzwk_mikrofon(struct c1_dzw_polaczenie *k, int poziom, int wyciszony);
/* 0.13.5 step 2: zone nr's session's microphone muted / not (DZWIEK_MIKROFON SESJA); in our state at once. */
void c1_dzwk_mik_sesja(struct c1_dzw_polaczenie *k, int nr, int wyciszony);
/* 0.13.5: watch the microphone's level (Ustawienia's "Powiedz coś": the card records while we do) / stop. */
void c1_dzwk_mik_sluchaj(struct c1_dzw_polaczenie *k, int tak);
/* 0.13.5 (gui only): its security screen is on top — silence to every listener / it is gone. */
void c1_dzwk_mik_wstrzymaj(struct c1_dzw_polaczenie *k, int tak);
/* 0.13.5: someone hears the microphone — C1 (mik.slucha_c1) or a session (sesje[].slucha, step 2): the sign is shown. */
int c1_dzwk_mik_slucha(const struct c1_dzw_polaczenie *k);

/* The speaker of the state: muted or 0 — with a ×; under 50 % — one wave; else two. */
int c1_dzwk_ikona(const struct c1_dzw_polaczenie *k); /* enum c1_ikona */

#endif
