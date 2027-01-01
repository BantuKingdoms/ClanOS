/* C1 — the system equalizer ("korektor", 0.12.3 step 2, ADR 0055 points 9–13; the owner's D2: A — ten bands as in a
 * graphic equalizer). Pure functions (host test test_korektor, fuzzing fuzz_korektor): the sound service runs it on the sum
 * of the streams, before the volume of C1; Ustawienia → Dźwięk → Korektor and gui show and remember its settings.
 *
 * Ten bands an octave apart (31 Hz … 16 kHz, the table C1_KOR_PASMA), each −12…+12 dB in steps of 0.5 dB — kept as a
 * whole number of half-decibels (int8_t −24…24). Each band is a peaking filter (biquad, R. Bristow-Johnson's "Audio EQ
 * Cookbook": at its middle exactly its gain, Q = √2 — one octave wide). Before the filters a level keeps the loudness of
 * the sound (0.13.0, ADR 0055 point 21: the curve's mean power over the octaves of 20 Hz … 20 kHz, K-weighted as LUFS
 * measures — c1_kor_waga) — the bands
 * raised are louder, those lowered quieter, the rest as before; the loudest point of the curve (also at each band's middle)
 * goes at most C1_DZW_ZAPAS above 100 %, and the limiter at the end of the path takes it (bringing the level down by that
 * loudest point instead would make "Więcej basu" turn everything but the bass 7 dB quieter). A flat
 * equalizer (all bands 0) computes nothing: the path stays transparent sample for sample. A change of the settings crosses
 * from the old filters to the new ones over one period (no click).
 *
 * The coefficients are computed once per change, not per sample; their sine, cosine, exponent and root are our own series
 * (no libm, no -ffast-math: the same numbers on the host, in the fuzzer and in C1 — as in c1_dzw_tor.c). The filters run
 * in doubles (a 31 Hz filter at 48 kHz in floats would add noise). The settings come from a steering client: every band is
 * checked (c1_kor_z_pol) before anything is computed from it. */
#ifndef C1_KOREKTOR_H
#define C1_KOREKTOR_H

#include <stdint.h>
#include "c1_jezyk.h"

#define C1_KOR_PASMA_N 10
#define C1_KOR_MAKS 24 /* half-decibels: ±12 dB */

/* The bands (rule 5: one table): X(index, the middle in Hz, the label under its slider). Octaves of 31.25 Hz. */
#define C1_KOR_PASMA(X)                                                                                            \
    X(0, 31.25, "31") X(1, 62.5, "62") X(2, 125.0, "125") X(3, 250.0, "250") X(4, 500.0, "500") X(5, 1000.0, "1k") \
    X(6, 2000.0, "2k") X(7, 4000.0, "4k") X(8, 8000.0, "8k") X(9, 16000.0, "16k")
double c1_kor_srodek(int pasmo);           /* Hz; 0 outside 0..C1_KOR_PASMA_N-1 */
const char *c1_kor_etykieta(int pasmo);    /* "31" … "16k"; "" outside */

/* The ready settings (D2; rule 5: a new one is a row): X(NAME, the name in C1, ten bands in half-decibels). */
#define C1_KOR_GOTOWE(X)                                                                                  \
    X(PLASKI, TS("Płaski"), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)                                                     \
    X(WIECEJ_BASU, TS("Więcej basu"), 12, 10, 8, 4, 2, 0, 0, 0, 0, 0)          /* +6 dB at 31 Hz, down to 0 at 1k */ \
    X(WYRAZNY_GLOS, TS("Wyraźny głos"), -4, -4, -2, 0, 2, 4, 6, 6, 2, 0)       /* the voice's 1–4 kHz up */         \
    X(LAPTOP, TS("Laptop"), -12, -8, 0, 2, -4, -2, 2, 4, 4, 2)  /* no bass small speakers cannot play, less "box" */ \
    X(SLUCHAWKI, TS("Słuchawki"), 4, 4, 2, 0, 0, 0, -2, -2, 2, 4)              /* softer 2–4 kHz, air on top */     \
    X(MUZYKA, TS("Muzyka"), 8, 6, 4, 0, -2, -2, 0, 4, 6, 6)                    /* a gentle "V" */                   \
    X(FILM, TS("Film"), 6, 6, 4, 0, 0, 2, 4, 4, 2, 0)                          /* the rumble and the dialogue */
#define C1_X_KOR_GOTOWE(n, ...) C1_KOR_##n,
enum { C1_KOR_GOTOWE(C1_X_KOR_GOTOWE) C1_KOR_GOTOWYCH };
const char *c1_kor_gotowe_nazwa(int nr);                    /* "" outside 0..C1_KOR_GOTOWYCH-1 */
void c1_kor_gotowe_pasma(int nr, int8_t pasma[C1_KOR_PASMA_N]); /* flat outside */
/* Which ready setting these bands are (the first equal row), or -1: "Własne" (the name of any other). */
int c1_kor_rozpoznaj(const int8_t pasma[C1_KOR_PASMA_N]);
const char *c1_kor_nazwa(const int8_t pasma[C1_KOR_PASMA_N]); /* the ready setting's name, or "Własne" */
int c1_kor_plaski(const int8_t pasma[C1_KOR_PASMA_N]);       /* 1: every band 0 */

/* In a message (DZWIEK_KOREKTOR, both ways: b, c, d): four bands a field, a byte each (two's complement), band
 * i in byte i % 4 of field i / 4, the last field's two top bytes 0. Inline: the check of the messages (c1_kom_dzwiek.c,
 * in every program) needs it without the filters. */
static inline void c1_kor_do_pol(const int8_t pasma[C1_KOR_PASMA_N], int32_t pola[3])
{
    uint32_t u[3] = { 0, 0, 0 };
    for (int i = 0; i < C1_KOR_PASMA_N; i++)
        u[i / 4] |= (uint32_t)(uint8_t)pasma[i] << (8 * (i % 4));
    for (int j = 0; j < 3; j++)
        pola[j] = (int32_t)u[j];
}
/* 0 and the bands, or -1 (pasma unchanged) when a band is beyond ±C1_KOR_MAKS or the unused bytes are not 0. */
static inline int c1_kor_z_pol(const int32_t pola[3], int8_t pasma[C1_KOR_PASMA_N])
{
    int8_t p[C1_KOR_PASMA_N];
    if (((uint32_t)pola[2] >> 16) != 0)
        return -1; /* bands 10 and 11 do not exist */
    for (int i = 0; i < C1_KOR_PASMA_N; i++) {
        p[i] = (int8_t)(uint8_t)((uint32_t)pola[i / 4] >> (8 * (i % 4)));
        if (p[i] > C1_KOR_MAKS || p[i] < -C1_KOR_MAKS)
            return -1;
    }
    for (int i = 0; i < C1_KOR_PASMA_N; i++)
        pasma[i] = p[i];
    return 0;
}

/* One band's filter, its coefficients divided by a0. */
struct c1_kor_filtr {
    double b0, b1, b2, a1, a2;
};
/* The filters of ten bands and the level before them (`wzm`, ADR 0055 point 21). Computed once per change. */
struct c1_kor_ustawienie {
    int8_t pasma[C1_KOR_PASMA_N];
    int plaski;
    double wzm;
    struct c1_kor_filtr f[C1_KOR_PASMA_N];
};
void c1_kor_policz(struct c1_kor_ustawienie *u, const int8_t pasma[C1_KOR_PASMA_N]);
/* The curve's gain at `hz` (0..24 kHz) as a power ratio |H|² — before the level `wzm` (tests: the dB at a band's middle). */
double c1_kor_moc(const struct c1_kor_ustawienie *u, double hz);

/* The running equalizer of the service: what it plays now, the filters' memory (two inputs and outputs of each band and
 * channel) and the two last frames of the sum (a filter that starts from a flat equalizer starts from them, without a
 * jump). */
struct c1_korektor {
    struct c1_kor_ustawienie teraz, nowe;
    int zmiana; /* `nowe` takes over in the next period */
    double x[C1_KOR_PASMA_N][2][2], y[C1_KOR_PASMA_N][2][2];
    double ostatnie[2][2]; /* [0]: the last frame, [1]: the one before it; by channel */
};
void c1_kor_start(struct c1_korektor *k); /* flat */
/* New bands (from the next period; equal to those playing: nothing). */
void c1_kor_ustaw(struct c1_korektor *k, const int8_t pasma[C1_KOR_PASMA_N]);
/* The equalizer on `ramki` ≤ C1_DZW_OKRES stereo frames of the sum, in place. Flat and no change: nothing at all.
 * Returns 1 when it computed anything (the service measures that time). */
int c1_kor_licz(struct c1_korektor *k, float *suma, uint32_t ramki);

/* 0.13.0 (ADR 0055 point 21): the K weighting of ITU-R BS.1770 at `hz` as a power ratio — how much a frequency counts in
 * the loudness (the equalizer and Clan Spatial Audio keep it). */
double c1_kor_waga(double hz);

/* Our own functions (exported for the test): sine and cosine for |x| ≤ 4, e^x for |x| ≤ 8, the square root for x ≥ 0. */
double c1_kor_sin(double x);
double c1_kor_cos(double x);
double c1_kor_exp(double x);
double c1_kor_pierw(double x);

#endif
