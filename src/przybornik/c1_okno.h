/* C1 przybornik — themes and window parts shared by the shell and the applications (ADR 0008,
 * docs/WYGLAD.md). Applications draw their own window frame (title, minimise, close); the screen
 * process only composes it and adds the shadow. */
#ifndef C1_OKNO_H
#define C1_OKNO_H

#include <stdint.h>

#include "c1_rysuj.h"

struct c1_motyw {
    uint32_t tlo, pole, linia, najechanie, zaznaczenie; /* 0xRRGGBB */
    uint32_t tekst, tekst2, tekst3;                    /* primary, secondary, muted */
    uint32_t akcent, na_akcencie, akcent_tekst;         /* accent fill, text on it, accent used as text */
    uint32_t panel_alfa;                                /* opacity of shell panels (0..255) */
};

/* 0 = light (default), 1 = dark — the value of the C1_UST_MOTYW setting. */
const struct c1_motyw *c1_motyw(int ciemny);

#define C1_OKNO_PROMIEN 12
#define C1_OKNO_TYTUL 44 /* title bar height */
#define C1_STREFA_TYTUL 40 /* the title bar ekran draws above a zone's picture (0.10.0 step 3, D1: sketch A) */
/* The shadow's margin inside the surface of a shell panel (gui): the panel itself starts this far inside — ekran's work
 * area ends at the bottom bar's visible edge, not at its surface (0.11.0 step 1, P3). */
#define C1_PANEL_MARGINES 16

enum c1_trafienie { C1_TR_BRAK = 0, C1_TR_TRESC, C1_TR_TYTUL, C1_TR_MINIMALIZUJ, C1_TR_ZAMKNIJ };

/* Window background, rounded corners, hairline border, title and the two buttons
 * (`najechany`: C1_TR_MINIMALIZUJ / C1_TR_ZAMKNIJ highlighted). */
void c1_ramka_okna(struct c1_obraz *o, const struct c1_motyw *m, const char *tytul, int aktywne, int najechany);
enum c1_trafienie c1_trafienie_ramki(uint32_t szer, uint32_t wys, int32_t x, int32_t y);
/* 0.28.0 (ADR 0101): the buttons of the frame, C1_RAMKA_* together. A window in the welcome screen's place cannot be
 * minimised (there is no bar to bring it back), nor closed while it writes a disk. */
#define C1_RAMKA_ZAMKNIJ 1u
#define C1_RAMKA_MINIMALIZUJ 2u
#define C1_RAMKA_WSZYSTKO 3u
void c1_ramka_przyciski(unsigned przyciski);

/* Scrolling of a list (0.10.0 step 4): how many rows `d` (C1_KOM_PRZEWIN c or d: 1/C1_PRZEWIN_ZABEK of a notch) is —
 * C1_WIERSZE_NA_ZABEK a notch, as in other systems; parts of a row wait in *reszta (one per list), a turn of the
 * direction drops them. */
#define C1_WIERSZE_NA_ZABEK 3
int c1_przewin_wiersze(int32_t *reszta, int32_t d);

/* Segmented control: `n` labels in a row, `wybrany` selected, `najechany` hovered (-1: none).
 * Returns nothing; c1_segment_trafienie gives the index under (x, y) or -1. */
void c1_segment(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h,
                const char *const *etykiety, int n, int wybrany, int najechany);
int c1_segment_trafienie(int32_t x, int32_t y, int32_t w, int32_t h, int n, int32_t px, int32_t py);

/* A button: drawn and hit-tested from the same rectangle, so the two can never disagree. */
/* outlined / accent fill / text on a field / 0.10.7: on a card (a field itself) — a light tint, stronger under the pointer */
enum c1_styl_przycisku { C1_PRZ_ZWYKLY, C1_PRZ_GLOWNY, C1_PRZ_CICHY, C1_PRZ_NA_KARCIE };
struct c1_przycisk {
    int32_t x, y, w, h;
    const char *etykieta;
    enum c1_styl_przycisku styl;
};
void c1_przycisk(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_przycisk *p, enum c1_cz cz, int najechany,
                 int aktywny);
/* Index of the button under (x, y) among `n`, or -1. */
int c1_przycisk_pod(const struct c1_przycisk *p, int n, int32_t x, int32_t y);

/* Switch 36×20; `niedostepny` = unavailable (muted). */
void c1_przelacznik(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int wlaczony,
                    int niedostepny);

/* A slider (0.12.0: the volume — the popover "Dźwięk", Ustawienia → Dźwięk, the pill of the volume keys): a track 4 px
 * from x to x + w at the height y (its middle), its part up to `wartosc` of `maks` in the accent (`szary`: grey — muted),
 * the white knob 16 px with a shadow (`najechany`: its outline stronger). */
void c1_suwak(struct c1_obraz *o, const struct c1_motyw *m, float x, float y, float w, int wartosc, int maks, int szary,
              int najechany);
/* The value under the pointer's x on such a slider (rounded, 0..maks). */
int c1_suwak_wartosc(float x, float w, int32_t px, int maks);

#endif
